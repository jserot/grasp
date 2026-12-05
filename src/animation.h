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

#pragma once

#include <QList>
#include <QSet>
#include <QString>

class Diagram;

// Animation of a simulation : a self-contained HTML page (readable by any browser) showing the diagrams of the model,
// with their active states highlighted, and the values of the signals, step by step (one step per date of the
// simulation results)
namespace Animation {
  // Writes the animation of the results [vcdFile] of the simulation of [diagrams] in [htmlFile]. [unsignedSignals] :
  // see VcdData
  bool write(const QList<Diagram*> &diagrams, const QString &title, const QString &vcdFile, const QString &htmlFile,
             const QSet<QString> &unsignedSignals, QString *error);
}
