/***********************************************************************/
/*                                                                     */
/*       This file is part of the Grasp software package               */
/*                                                                     */
/*  Copyright (c) 2019-present, Jocelyn SEROT (jocelyn.serot@uca.fr)   */
/*                       All rights reserved.                          */
/*                                                                     */
/*    This source code is licensed under the license found in the      */
/*      LICENSE file in the root directory of this source tree.        */
/*                                                                     */
/***********************************************************************/

#include "animation.h"
#include "diagram.h"
#include "state.h"
#include "vcdViewer.h"

#include <QBuffer>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>
#include <algorithm>

// The page : the picture of the diagrams, with an SVG overlay holding a (hidden) box for each state, the signal
// values in a table and the controls. %DATA% is replaced by the JSON description of the animation :
//   { title, width, height (of the picture, in CSS pixels), image (PNG data URL),
//     boxes: [ { d (diagram), s (state), x, y, w, h } ], signals: [ { name, kind (event, state or value) } ],
//     steps: [ { t (date), v: [ value of each signal ] } ] }
static const char *htmlTemplate = R"HTML(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<title>Simulation</title>
<style>
  body { font-family: -apple-system, "Segoe UI", Helvetica, Arial, sans-serif; margin: 0; color: #222; }
  header { position: sticky; top: 0; z-index: 1; display: flex; flex-wrap: wrap; align-items: center; gap: 8px;
           padding: 8px 12px; background: #f4f4f4; border-bottom: 1px solid #ccc; }
  h1 { font-size: 16px; margin: 0 10px 0 0; }
  button { font-size: 14px; min-width: 36px; padding: 3px 8px; }
  #slider { flex: 1; min-width: 150px; }
  #time { min-width: 170px; font-variant-numeric: tabular-nums; }
  label { font-size: 13px; }
  main { display: flex; flex-wrap: wrap; align-items: flex-start; gap: 20px; padding: 12px; }
  #pic { position: relative; flex: none; }
  #pic img { display: block; width: 100%; }
  #pic svg { position: absolute; left: 0; top: 0; width: 100%; height: 100%; }
  .box { fill: none; stroke: none; }
  .box.on { fill: #ffd54f; stroke: #e69500; stroke-width: 2.5; mix-blend-mode: multiply; }
  .box.on.new { fill: #ffb74d; stroke: #d84315; }
  table { border-collapse: collapse; font-size: 13px; }
  th, td { border-bottom: 1px solid #ddd; padding: 3px 10px; text-align: left; }
  td.v { font-family: Menlo, Consolas, monospace; min-width: 60px; }
  tr.chg td.v { background: #fff3c4; font-weight: bold; }
  tr.ev td.v { background: #ffe0b2; font-weight: bold; color: #d84315; }
  .hint { margin-top: 10px; color: #777; font-size: 12px; }
</style>
</head>
<body>
<header>
  <h1 id="title"></h1>
  <button id="first" title="First step (Home)">|&#x25C0;</button>
  <button id="prev" title="Previous step (Left arrow)">&#x25C0;</button>
  <button id="play" title="Play / pause (Space)">Play</button>
  <button id="next" title="Next step (Right arrow)">&#x25B6;</button>
  <button id="last" title="Last step (End)">&#x25B6;|</button>
  <input id="slider" type="range" min="0" value="0">
  <span id="time"></span>
  <label>Speed <select id="speed">
    <option value="2000">0.5 step/s</option><option value="1000" selected>1 step/s</option>
    <option value="500">2 steps/s</option><option value="250">4 steps/s</option></select></label>
  <label>Zoom <select id="zoom">
    <option value="0.5">50%</option><option value="0.75">75%</option><option value="1" selected>100%</option>
    <option value="1.5">150%</option><option value="2">200%</option></select></label>
</header>
<main>
  <div id="pic"><img id="img" alt="diagrams"><svg id="overlay"></svg></div>
  <div>
    <table><thead><tr><th>Signal</th><th>Value</th></tr></thead><tbody id="values"></tbody></table>
    <div class="hint">Active states are highlighted (darker : just entered).<br>
      Highlighted values : changed at this step.</div>
  </div>
</main>
<script>
const D = %DATA%;
const $ = id => document.getElementById(id);
const n = D.steps.length;
let cur = 0, timer = null;

document.title = D.title + " - simulation";
$("title").textContent = D.title;
$("img").src = D.image;
const overlay = $("overlay");
overlay.setAttribute("viewBox", "0 0 " + D.width + " " + D.height);
const boxes = {};
const key = (d, s) => d + "\u0000" + s;
for ( const b of D.boxes ) {
  const r = document.createElementNS("http://www.w3.org/2000/svg", "rect");
  for ( const [a, v] of [["x", b.x], ["y", b.y], ["width", b.w], ["height", b.h], ["rx", 10], ["ry", 10]] )
    r.setAttribute(a, v);
  r.setAttribute("class", "box");
  overlay.appendChild(r);
  boxes[key(b.d, b.s)] = r;
  }
const rows = D.signals.map(s => {
  const tr = document.createElement("tr");
  const name = document.createElement("td"), val = document.createElement("td");
  name.textContent = s.name;
  val.className = "v";
  tr.append(name, val);
  $("values").appendChild(tr);
  return { tr: tr, val: val };
  });
const states = []; // Signals giving the state of a diagram ("<diagram>.state")
D.signals.forEach((s, k) => { if ( s.kind == "state" && s.name.endsWith(".state") ) states.push({ k: k, d: s.name.slice(0, -6) }); });

function setZoom() { $("pic").style.width = (D.width * $("zoom").value) + "px"; }

function show(i) {
  cur = Math.max(0, Math.min(n - 1, i));
  const v = D.steps[cur].v, pv = cur > 0 ? D.steps[cur-1].v : null;
  $("slider").value = cur;
  $("time").textContent = "t = " + D.steps[cur].t + "   (step " + (cur + 1) + " / " + n + ")";
  for ( const k in boxes ) boxes[k].setAttribute("class", "box");
  for ( const s of states ) {
    const r = boxes[key(s.d, v[s.k])];
    if ( r ) r.setAttribute("class", "box on" + (pv && pv[s.k] != v[s.k] ? " new" : ""));
    }
  D.signals.forEach((s, k) => {
    const row = rows[k];
    if ( s.kind == "event" ) {
      row.val.textContent = v[k] ? "present" : "";
      row.tr.className = v[k] ? "ev" : "";
      }
    else {
      row.val.textContent = v[k];
      row.tr.className = pv && pv[k] != v[k] ? "chg" : "";
      }
    });
}

function stop() { if ( timer ) { clearInterval(timer); timer = null; } $("play").textContent = "Play"; }
function play() {
  if ( timer ) { stop(); return; }
  if ( cur == n - 1 ) show(0);
  $("play").textContent = "Pause";
  timer = setInterval(() => { if ( cur >= n - 1 ) stop(); else show(cur + 1); }, Number($("speed").value));
}

$("slider").max = n - 1;
$("slider").addEventListener("input", e => { stop(); show(Number(e.target.value)); });
$("first").onclick = () => { stop(); show(0); };
$("prev").onclick = () => { stop(); show(cur - 1); };
$("next").onclick = () => { stop(); show(cur + 1); };
$("last").onclick = () => { stop(); show(n - 1); };
$("play").onclick = play;
$("speed").onchange = () => { if ( timer ) { stop(); play(); } };
$("zoom").onchange = setZoom;
document.addEventListener("keydown", e => {
  if ( e.target.tagName == "SELECT" ) return;
  switch ( e.key ) {
    case "ArrowLeft": stop(); show(cur - 1); break;
    case "ArrowRight": stop(); show(cur + 1); break;
    case "Home": stop(); show(0); break;
    case "End": stop(); show(n - 1); break;
    case " ": play(); break;
    default: return;
    }
  e.preventDefault();
  });
setZoom();
show(0);
</script>
</body>
</html>
)HTML";

static QString kindName(VcdSignal::Kind kind)
{
  switch ( kind ) {
    case VcdSignal::Event: return "event";
    case VcdSignal::State: return "state";
    default: return "value";
    }
}

bool Animation::write(const QList<Diagram*> &diagrams, const QString &title, const QString &vcdFile,
                      const QString &htmlFile, const QSet<QString> &unsignedSignals, QString *error)
{
  VcdData data;
  data.unsignedSignals = unsignedSignals;
  if ( ! data.read(vcdFile, error) ) return false;
  QFileInfo fi(vcdFile);
  data.reorder(fi.path() + "/" + fi.completeBaseName() + ".gtkw"); // The signal order chosen by the user, if any

  // One step per date of the results
  QList<qint64> times;
  {
    QSet<qint64> dates;
    for ( const VcdSignal &s: data.tracks )
      for ( const VcdSignal::Change &c: s.changes ) dates.insert(c.time);
    times = QList<qint64>(dates.begin(), dates.end());
    std::sort(times.begin(), times.end());
  }
  if ( times.isEmpty() ) { *error = "The simulation results are empty"; return false; }

  // The picture of the diagrams, twice the scene size (for a sharper display), and the boxes of the states
  const qreal scale = 2.0;
  QMap<Diagram*,QPointF> origins;
  QImage image = Diagram::renderModel(diagrams, scale, &origins);
  if ( image.isNull() ) { *error = "All the diagrams are empty"; return false; }
  QByteArray png;
  QBuffer buffer(&png);
  buffer.open(QIODevice::WriteOnly);
  image.save(&buffer, "PNG");
  QJsonArray boxes;
  for ( auto i = origins.cbegin(); i != origins.cend(); ++i ) {
    for ( State *s: i.key()->states() ) {
      if ( s->isPseudo() ) continue;
      QRectF r = s->mapToScene(s->polygon().boundingRect()).boundingRect().translated(i.value());
      boxes.append(QJsonObject { { "d", i.key()->getName() }, { "s", s->getId() },
                                 { "x", r.x() }, { "y", r.y() }, { "w", r.width() }, { "h", r.height() } });
      }
    }

  QJsonArray signalList;
  for ( const VcdSignal &s: data.tracks )
    signalList.append(QJsonObject { { "name", s.name }, { "kind", kindName(s.kind) } });
  QJsonArray steps;
  for ( qint64 t: times ) {
    QJsonArray values;
    for ( const VcdSignal &s: data.tracks ) values.append(s.valueAt(t));
    QString date = QString::number(t * data.timeScale) + (data.timeUnit.isEmpty() ? "" : " " + data.timeUnit);
    steps.append(QJsonObject { { "t", date }, { "v", values } });
    }

  QJsonObject root {
    { "title", title },
    { "width", image.width() / scale },
    { "height", image.height() / scale },
    { "image", "data:image/png;base64," + QString::fromLatin1(png.toBase64()) },
    { "boxes", boxes },
    { "signals", signalList },
    { "steps", steps } };
  QString json = QString::fromUtf8(QJsonDocument(root).toJson(QJsonDocument::Compact));
  json.replace("</", "<\\/"); // Cannot close the script element
  QString html = QString::fromUtf8(htmlTemplate);
  html.replace("%DATA%", json);

  QFile file(htmlFile);
  if ( ! file.open(QIODevice::WriteOnly | QIODevice::Text) || file.write(html.toUtf8()) < 0 ) {
    *error = "Cannot write file " + htmlFile;
    return false;
    }
  return true;
}
