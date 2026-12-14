#include "playbacksources.h"

#include <QStringList>

QString mediaSourceLabel(const MediaSourceInfo &source, int index)
{
    QStringList parts;
    const QString name = source.name.trimmed();
    if (!name.isEmpty()) {
        parts.append(name);
    }

    if (source.width > 0 && source.height > 0) {
        const QString resolution =
            QStringLiteral("%1×%2").arg(source.width).arg(source.height);
        if (!name.contains(resolution)) {
            parts.append(resolution);
        }
    }

    const QString container = source.container.trimmed().toUpper();
    if (!container.isEmpty()
        && !name.contains(container, Qt::CaseInsensitive)) {
        parts.append(container);
    }

    if (source.bitrate > 0) {
        parts.append(QStringLiteral("%1 Mbps")
                         .arg(static_cast<double>(source.bitrate) / 1000000.0, 0, 'f', 1));
    }

    if (parts.isEmpty()) {
        parts.append(QStringLiteral("Source %1").arg(index + 1));
    }
    return parts.join(QStringLiteral(" · "));
}

int mediaSourceIndexForId(const QVector<MediaSourceInfo> &sources, const QString &id)
{
    if (id.isEmpty()) {
        return -1;
    }
    for (int i = 0; i < sources.size(); ++i) {
        if (sources.at(i).id == id) {
            return i;
        }
    }
    return -1;
}
