#pragma once

#include <QObject>
#include <QString>

class ImageUrl : public QObject
{
    Q_OBJECT
    Q_PROPERTY(qreal pixelRatio READ pixelRatio WRITE setPixelRatio NOTIFY pixelRatioChanged)

public:
    explicit ImageUrl(QObject *parent = nullptr);

    qreal pixelRatio() const;
    void setPixelRatio(qreal pixelRatio);

    Q_INVOKABLE QString build(const QString &itemId,
                              const QString &imageType,
                              int imageIndex,
                              const QString &tag,
                              int width,
                              int height,
                              int quality) const;

signals:
    void pixelRatioChanged();

private:
    qreal m_pixelRatio = 1.0;
};
