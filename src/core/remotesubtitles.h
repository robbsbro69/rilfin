#pragma once

#include <QJsonArray>
#include <QString>
#include <QVariantList>

QString normalizeSubtitleLanguage(const QString &language);
QString subtitleLanguageLabel(const QString &code);
bool languageMatchesTrack(const QString &trackLanguage,
                          const QString &trackTitle,
                          const QString &preferred);
QVariantList parseRemoteSubtitles(const QJsonArray &items);
