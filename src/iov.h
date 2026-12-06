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

#include <QString>
#include <optional>
#include "stimulus.h"

enum class IoKind {
  IoIn=0,
  IoOut,
  IoVar
};

QString toString(IoKind k);
std::optional<IoKind> ioKindFromString(const QString &s);

// Note: the order of the values is the one of the items of the type selector in the IO panel (see iovPanel.cpp)
enum class IoType {
  TyEvent=0,
  TyInt,   // int (signed, unsized) or int<min:max> (range)
  TyUint,  // uint<n> (unsigned, n bits)
  TySint,  // sint<n> (signed, n bits)
  TyBool
};

QString toString(IoType t);
// Also accepts the integer types with a size annotation ("int<min:max>", "uint<n>", "sint<n>", see intSizeError),
// whose annotation ("min:max", "n", or an empty string for the other types) is then written in [size] if given.
// The type "int<n>" of the previous versions of RFSM is read as "uint<n>"
std::optional<IoType> ioTypeFromString(QString s, QString *size = nullptr);

// Size annotations of integer types : "n" (number of bits, required, 1 <= n <= 64) for uint and sint, "min:max"
// (range of values, optional, min <= max, negative limits allowed) for int. Returns the error for [size] (an empty
// string if it is valid, an empty size meaning "no annotation"), and normalizes [size] (removes the spaces) if
// [normalized] is given
QString intSizeError(IoType type, const QString &size, QString *normalized = nullptr);

// Whether a size annotation is required (uint, sint), allowed (int) or not (event, bool) for a type
bool sizeRequired(IoType type);
bool sizeAllowed(IoType type);

/* Base abstract class for model inputs, outputs and variables */

class Iov
{
public:
  QString name;
  IoType type;
  QString size; // Size annotation of an integer (see intSizeError) : "" (int), "0:9" (int<0:9>), "8" (uint<8>), ...

public:
  Iov(const QString& name, const IoType& type)
    : name(name), type(type) {};
  virtual ~Iov() = default;

  virtual IoKind kind() const = 0;
  virtual Iov* clone() const = 0;

  virtual QString toString(void);
  QString typeString() const; // RFSM type, with its size annotation, if any ("uint<8>", for ex.)
  // Values of type uint<n> and int<min:max> with min >= 0 are unsigned (this is used to read the VCD files)
  bool isUnsigned() const;
  };

class Input : public Iov
{
public:
  Input(const QString& name, const IoType& type, const Stimulus& stim)
    : Iov(name, type), stim(stim) {}

  IoKind kind() const override { return IoKind::IoIn; }
  Input* clone() const override { return new Input(*this); }
public:
  Stimulus stim;
};

class Output : public Iov
{
public:
  Output(const QString& name, const IoType& type)
    : Iov(name, type) {}
  IoKind kind() const override { return IoKind::IoOut; }
  Output* clone() const override { return new Output(*this); }
private:
};

class Variable : public Iov
{
public:
  Variable(const QString& name, const IoType& type)
    : Iov(name, type) {}
  IoKind kind() const override { return IoKind::IoVar; }
  Variable* clone() const override { return new Variable(*this); }
private:
};

QString toString(QList<Iov*> vs, QString sep=", ", bool withType=true);
