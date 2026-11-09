#pragma once

#include <QColor>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

struct ThemeAccent
{
    QString id;
    QString name;
    QString color;
};

struct ThemeDefinition
{
    QString id;
    QString name;
    bool light = false;
    QString background;
    QString backgroundElevated;
    QString navRailBackground;
    QString surface;
    QString surfaceRaised;
    QString surfaceHover;
    QString surfaceActive;
    QString hairline;
    QString lineStrong;
    QString textPrimary;
    QString textSecondary;
    QString textTertiary;
    QString textDisabled;
    QString skeleton;
    QString skeletonHighlight;
    QString success;
    QString danger;
    QString defaultAccent;
    QList<ThemeAccent> accents;
};

class ThemePalette
{
public:
    static const QList<ThemeDefinition> &themes();
    static ThemeDefinition themeById(const QString &themeId);
    static QVariantList themeListVariant();
    static QVariantList accentsVariant(const QString &themeId);
    static QVariantMap resolve(const QString &themeId,
                               const QString &accentId,
                               const QString &backdropDimming = QStringLiteral("normal"));

    static double relativeLuminance(const QColor &color);
    static double contrastRatio(const QColor &first, const QColor &second);
};
