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

#include "fragment.h"
#include <QRegularExpression>

#include <QString>
#include <QPair>
#include <QList>
#include <QJsonObject>
#include <QJsonArray>

QJsonObject Fragment::toJson() const
{
        QJsonObject json;
        json["inps"] = mapToJsonArray(ctx.inps);
        json["outps"] = mapToJsonArray(ctx.outps);
        json["vars"] = mapToJsonArray(ctx.vars);
        // The sizes in the casts ("n::int<16>", for ex.) are not sent either : the compiler server gives the same
        // (shared) type to all the "int" of the contexts, and a size given to this type by a check would remain for
        // all the following checks (making them fail wrongly). As in the contexts, the sizes are only checked when
        // the whole model is compiled
        static const QRegularExpression sizedCast("::\\s*int\\s*<[^>]*>");
        json["obj"] = QString(obj).replace(sizedCast, "::int");
        return json;
}

Fragment Fragment::fromJson(const QJsonObject &json)
{
        return Fragment(
            jsonArrayToMap(json["inps"].toArray()),
            jsonArrayToMap(json["outps"].toArray()),
            jsonArrayToMap(json["vars"].toArray()),
            json["obj"].toString()
        );
}

QJsonArray Fragment::mapToJsonArray(const QMap<QString, QString> &map)
{
        QJsonArray arr;
        for (auto i = map.cbegin(), end = map.cend(); i != end; ++i) {
            QJsonObject o;
            o["id"] = i.key();
            // The compiler server only accepts basic type names (int, bool, event) in the context of a fragment : the
            // size annotation of an int ("int<8>", for ex.) is not sent. The sizes are only checked when the whole
            // model is compiled
            QString type = i.value();
            int lt = type.indexOf('<');
            o["type"] = lt < 0 ? type : type.left(lt).trimmed();
            arr.append(o);
        }
        return arr;
}

QMap<QString,QString> Fragment::jsonArrayToMap(const QJsonArray &arr)
{
        QMap<QString,QString> r;
        for (const auto &val : arr) {
            QJsonObject o = val.toObject();
            r.insert(o["id"].toString(), o["type"].toString());
        }
        return r;
}
