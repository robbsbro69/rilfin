#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

class PlaylistQueue
{
public:
    enum class RepeatMode
    {
        Off,
        One,
        All,
    };

    void setItems(const QStringList &items, int startIndex = 0);
    void clear();

    bool isActive() const;
    int size() const;
    int index() const;
    const QStringList &items() const;

    QString current() const;
    QString peekNext(bool automatic = false) const;
    QString peekPrevious() const;
    bool hasNext(bool automatic = false) const;
    bool hasPrevious() const;

    QString takeNext(bool automatic = false);
    QString takePrevious();

    RepeatMode repeatMode() const;
    void setRepeatMode(RepeatMode mode);
    bool shuffle() const;
    void setShuffle(bool shuffle, quint32 seed = 0);

private:
    int currentItemIndex() const;
    void rebuildOrder(int currentItem, quint32 seed);

    QStringList m_items;
    QVector<int> m_order;
    RepeatMode m_repeat = RepeatMode::Off;
    bool m_shuffle = false;
    int m_index = -1;
};
