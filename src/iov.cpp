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
  case IoType::TyBool: return QString("bool");
  }
}

QString intSizeError(const QString &size, QString *normalized)
{
  QString s = size;
  s.remove(' ');
  if ( normalized ) *normalized = s;
  if ( s.isEmpty() ) return QString();
  static const QRegularExpression re("^(\\d+)(:(\\d+))?$");
  QRegularExpressionMatch m = re.match(s);
  if ( ! m.hasMatch() ) return "the size must be a number of bits (ex: 8) or a range min:max (ex: 0:9)";
  bool ok1, ok2 = true;
  qlonglong n = m.captured(1).toLongLong(&ok1);
  if ( m.captured(3).isEmpty() ) {
    if ( ! ok1 || n < 1 || n > 64 ) return "the number of bits must be between 1 and 64";
    }
  else {
    qlonglong hi = m.captured(3).toLongLong(&ok2);
    if ( ! ok1 || ! ok2 ) return "the range limits are too large";
    if ( n > hi ) return "the lower limit of the range must not be greater than the upper one";
    }
  return QString();
}

std::optional<IoType> ioTypeFromString(QString s, QString *size)
{
  if ( size ) size->clear();
  static const QRegularExpression sized("^\\s*int\\s*<(.*)>\\s*$");
  QRegularExpressionMatch m = sized.match(s);
  if ( m.hasMatch() ) {
    QString normalized;
    if ( ! intSizeError(m.captured(1), &normalized).isEmpty() ) return std::nullopt;
    if ( size ) *size = normalized;
    return IoType::TyInt;
    }
  if ( s == "event" ) return IoType::TyEvent;
  else if ( s == "int" ) return IoType::TyInt;
  else if ( s == "bool" ) return IoType::TyBool;
  else return std::nullopt;
}

QString Iov::typeString() const
{
  return type == IoType::TyInt && ! size.isEmpty() ? "int<" + size + ">" : ::toString(type);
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

