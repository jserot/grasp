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

#include "iov.h"
#include <optional>
#include <QRegularExpression>
#include <climits>

QString toString(IoKind k)
{
  switch ( k ) {
  case IoKind::IoIn: return QString("in");
  case IoKind::IoOut: return QString("out");
  case IoKind::IoVar: return QString("var");
  }
}

std::optional<IoKind> ioKindFromString(const QString &s)
{
  if ( s == "in" ) return IoKind::IoIn;
  else if ( s == "out" ) return IoKind::IoOut;
  else if ( s == "var" ) return IoKind::IoVar;
  else return std::nullopt;
}

QString toString(IoType t)
{
  switch ( t ) {
  case IoType::TyEvent: return QString("event");
  case IoType::TyInt: return QString("int");
  case IoType::TyUint: return QString("uint");
  case IoType::TySint: return QString("sint");
  case IoType::TyBool: return QString("bool");
  }
}

bool sizeRequired(IoType type) { return type == IoType::TyUint || type == IoType::TySint; }

bool sizeAllowed(IoType type) { return type == IoType::TyInt || sizeRequired(type); }

QString intSizeError(IoType type, const QString &size, QString *normalized)
{
  QString s = size;
  s.remove(' ');
  if ( normalized ) *normalized = s;
  if ( ! sizeAllowed(type) ) return s.isEmpty() ? QString() : "no size for type " + toString(type);
  if ( s.isEmpty() )
    return sizeRequired(type) ? "a number of bits is required for type " + toString(type) + " (ex: 8)" : QString();
  if ( sizeRequired(type) ) {
    static const QRegularExpression bits("^\\d+$");
    if ( ! bits.match(s).hasMatch() ) return "the size must be a number of bits (ex: 8)";
    bool ok;
    qlonglong n = s.toLongLong(&ok);
    if ( ! ok || n < 1 || n > 64 ) return "the number of bits must be between 1 and 64";
    return QString();
    }
  // int : range min:max
  static const QRegularExpression range("^(-?\\d+):(-?\\d+)$");
  QRegularExpressionMatch m = range.match(s);
  if ( ! m.hasMatch() )
    return "the size of an int must be a range min:max (ex: 0:9 or -8:7) ; use uint or sint for a number of bits";
  bool ok1, ok2;
  qlonglong lo = m.captured(1).toLongLong(&ok1);
  qlonglong hi = m.captured(2).toLongLong(&ok2);
  if ( ! ok1 || ! ok2 || lo < INT_MIN || hi > INT_MAX ) return "the range limits are too large";
  if ( lo > hi ) return "the lower limit of the range must not be greater than the upper one";
  return QString();
}

std::optional<IoType> ioTypeFromString(QString s, QString *size)
{
  if ( size ) size->clear();
  static const QRegularExpression sized("^\\s*(u|s)?int\\s*<(.*)>\\s*$");
  QRegularExpressionMatch m = sized.match(s);
  if ( m.hasMatch() ) {
    IoType type = m.captured(1) == "u" ? IoType::TyUint : m.captured(1) == "s" ? IoType::TySint : IoType::TyInt;
    QString annot = m.captured(2);
    if ( type == IoType::TyInt && ! annot.contains(':') ) type = IoType::TyUint; // Old form of uint<n>
    QString normalized;
    if ( ! intSizeError(type, annot, &normalized).isEmpty() ) return std::nullopt;
    if ( size ) *size = normalized;
    return type;
    }
  s = s.trimmed();
  if ( s == "event" ) return IoType::TyEvent;
  else if ( s == "int" ) return IoType::TyInt;
  else if ( s == "bool" ) return IoType::TyBool;
  else return std::nullopt; // Note: "uint" and "sint" require a size
}

QString Iov::typeString() const
{
  return sizeAllowed(type) && ! size.isEmpty() ? ::toString(type) + "<" + size + ">" : ::toString(type);
}

bool Iov::isUnsigned() const
{
  if ( type == IoType::TyUint ) return true;
  if ( type == IoType::TyInt && ! size.isEmpty() ) return ! size.startsWith('-'); // int<min:max> with min >= 0
  return false;
}

QString Iov::toString(void)
{
  QString r;
  r = ::toString(this->kind()) + " " + name + " : " + typeString();
  return r;
}

QString toString(QList<Iov*> vs, QString sep, bool withType) 
{
  QStringList rs;
  for (const auto& v : vs) {
    if ( withType )
      rs << v->name + ": " + v->typeString();
    else
      rs << v->name;
    }
  return rs.join(sep);
}

