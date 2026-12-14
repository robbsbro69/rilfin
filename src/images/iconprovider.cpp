#include "iconprovider.h"

#include <QColor>
#include <QFile>
#include <QHash>
#include <QImage>
#include <QPainter>
#include <QSvgRenderer>
#include <QStringList>

namespace {

const QHash<QString, QString> &phosphorNames()
{
    static const QHash<QString, QString> names{
        { QStringLiteral("home"), QStringLiteral("house") },
        { QStringLiteral("home-fill"), QStringLiteral("house-fill") },
        { QStringLiteral("search"), QStringLiteral("magnifying-glass") },
        { QStringLiteral("search-fill"), QStringLiteral("magnifying-glass-fill") },
        { QStringLiteral("film"), QStringLiteral("film-slate") },
        { QStringLiteral("film-fill"), QStringLiteral("film-slate-fill") },
        { QStringLiteral("tv"), QStringLiteral("television-simple") },
        { QStringLiteral("tv-fill"), QStringLiteral("television-simple-fill") },
        { QStringLiteral("layers"), QStringLiteral("squares-four") },
        { QStringLiteral("layers-fill"), QStringLiteral("squares-four-fill") },
        { QStringLiteral("grid"), QStringLiteral("squares-four") },
        { QStringLiteral("grid-fill"), QStringLiteral("squares-four-fill") },
        { QStringLiteral("settings"), QStringLiteral("gear-six") },
        { QStringLiteral("settings-fill"), QStringLiteral("gear-six-fill") },
        { QStringLiteral("languages"), QStringLiteral("translate") },
        { QStringLiteral("languages-fill"), QStringLiteral("translate-fill") },
        { QStringLiteral("volume-2"), QStringLiteral("speaker-high") },
        { QStringLiteral("volume-x"), QStringLiteral("speaker-x") },
        { QStringLiteral("maximize"), QStringLiteral("corners-out") },
        { QStringLiteral("minimize"), QStringLiteral("corners-in") },
        { QStringLiteral("rotate-ccw"), QStringLiteral("arrow-counter-clockwise") },
        { QStringLiteral("rotate-cw"), QStringLiteral("arrow-clockwise") },
        { QStringLiteral("help-circle"), QStringLiteral("question") },
        { QStringLiteral("heart-filled"), QStringLiteral("heart-fill") },
        { QStringLiteral("play"), QStringLiteral("play-fill") },
        { QStringLiteral("pause"), QStringLiteral("pause-fill") },
        { QStringLiteral("book"), QStringLiteral("book-open") },
        { QStringLiteral("book-fill"), QStringLiteral("book-open-fill") },
        { QStringLiteral("music"), QStringLiteral("music-notes") },
        { QStringLiteral("music-fill"), QStringLiteral("music-notes-fill") },
    };
    return names;
}

QByteArray iconBytes(const QString &name)
{
    QString file = phosphorNames().value(name, name);
    if (file.endsWith(QStringLiteral("-fill"))) {
        const QString base = file.left(file.size() - 5);
        file = phosphorNames().value(base, base) + QStringLiteral("-fill");
    }
    const QStringList paths{
        QStringLiteral(":/qt/qml/Rilfin/qml/assets/icons/phosphor/%1.svg").arg(file),
        QStringLiteral(":/qt/qml/Rilfin/qml/assets/icons/phosphor/%1.svg")
            .arg(file.endsWith(QStringLiteral("-fill"))
                     ? file.left(file.size() - 5)
                     : file),
        QStringLiteral(":/qt/qml/Rilfin/qml/assets/brand/%1.svg").arg(name),
    };
    for (const QString &path : paths) {
        QFile fileHandle(path);
        if (fileHandle.open(QIODevice::ReadOnly)) {
            return fileHandle.readAll();
        }
    }
    return {};
}

} // namespace

IconProvider::IconProvider()
    : QQuickImageProvider(QQuickImageProvider::Image)
{
}

QImage IconProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize)
{
    const QStringList parts = id.split(QLatin1Char('/'), Qt::KeepEmptyParts);
    if (parts.size() < 2) {
        return {};
    }

    const QString name = parts.at(0);
    QString colorName = parts.at(1);
    if (colorName.size() != 6 && colorName.size() != 8) {
        colorName = QStringLiteral("f4f4f2");
    }

    const QColor color(QStringLiteral("#") + colorName);
    if (!color.isValid()) {
        return {};
    }

    QColor secondaryColor = color;
    if (parts.size() >= 3) {
        const QString secondName = parts.at(2);
        if (secondName.size() == 6 || secondName.size() == 8) {
            const QColor candidate(QStringLiteral("#") + secondName);
            if (candidate.isValid()) {
                secondaryColor = candidate;
            }
        }
    }

    QByteArray svg = iconBytes(name);
    if (svg.isEmpty()) {
        return {};
    }
    svg.replace("currentColor", color.name(QColor::HexRgb).toUtf8());
    svg.replace("secondaryColor", secondaryColor.name(QColor::HexRgb).toUtf8());
    svg.replace("#F4F4F2", color.name(QColor::HexRgb).toUtf8());
    svg.replace("#f4f4f2", color.name(QColor::HexRgb).toUtf8());
    svg.replace("#FFFFFF", color.name(QColor::HexRgb).toUtf8());
    svg.replace("#ffffff", color.name(QColor::HexRgb).toUtf8());

    QSvgRenderer renderer(svg);
    if (!renderer.isValid()) {
        return {};
    }

    QSize target = requestedSize;
    if (!target.isValid() || target.isEmpty()) {
        target = renderer.defaultSize();
    }
    if (!target.isValid() || target.isEmpty()) {
        target = QSize(24, 24);
    } else if (renderer.defaultSize().isValid() && !renderer.defaultSize().isEmpty()) {
        target = renderer.defaultSize().scaled(target, Qt::KeepAspectRatio);
    }

    QImage image(target, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing, true);
    renderer.render(&painter);
    painter.end();

    if (size) {
        *size = image.size();
    }
    return image;
}
