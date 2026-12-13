#pragma once

#include "models/mediaitem.h"

#include <QString>
#include <QVector>

QString mediaSourceLabel(const MediaSourceInfo &source, int index = 0);
int mediaSourceIndexForId(const QVector<MediaSourceInfo> &sources, const QString &id);
