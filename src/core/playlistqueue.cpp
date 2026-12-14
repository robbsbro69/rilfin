#include "playlistqueue.h"

#include <algorithm>
#include <random>

void PlaylistQueue::setItems(const QStringList &items, int startIndex)
{
    m_items.clear();
    m_order.clear();
    m_index = -1;
    for (const QString &item : items) {
        const QString trimmed = item.trimmed();
        if (!trimmed.isEmpty()) {
            m_items.append(trimmed);
        }
    }
    if (m_items.isEmpty()) {
        return;
    }
    m_index = std::clamp(startIndex, 0, static_cast<int>(m_items.size()) - 1);
    rebuildOrder(m_index, 0);
}

void PlaylistQueue::clear()
{
    m_items.clear();
    m_order.clear();
    m_index = -1;
}

bool PlaylistQueue::isActive() const
{
    return m_index >= 0 && m_index < m_order.size();
}

int PlaylistQueue::size() const
{
    return m_items.size();
}

int PlaylistQueue::index() const
{
    return m_index;
}

const QStringList &PlaylistQueue::items() const
{
    return m_items;
}

QString PlaylistQueue::current() const
{
    if (!isActive()) {
        return QString();
    }
    return m_items.at(m_order.at(m_index));
}

QString PlaylistQueue::peekNext(bool automatic) const
{
    if (!isActive()) {
        return QString();
    }
    if (automatic && m_repeat == RepeatMode::One) {
        return current();
    }
    if (m_index + 1 < m_order.size()) {
        return m_items.at(m_order.at(m_index + 1));
    }
    if (m_repeat == RepeatMode::All && !m_order.isEmpty()) {
        return m_items.at(m_order.first());
    }
    return QString();
}

QString PlaylistQueue::peekPrevious() const
{
    if (!isActive()) {
        return QString();
    }
    if (m_index > 0) {
        return m_items.at(m_order.at(m_index - 1));
    }
    if (m_repeat == RepeatMode::All && !m_order.isEmpty()) {
        return m_items.at(m_order.last());
    }
    return QString();
}

bool PlaylistQueue::hasNext(bool automatic) const
{
    if (!isActive()) {
        return false;
    }
    if (automatic && m_repeat == RepeatMode::One) {
        return true;
    }
    if (m_index + 1 < m_order.size()) {
        return true;
    }
    return m_repeat == RepeatMode::All && !m_order.isEmpty();
}

bool PlaylistQueue::hasPrevious() const
{
    if (!isActive()) {
        return false;
    }
    return m_index > 0 || (m_repeat == RepeatMode::All && !m_order.isEmpty());
}

QString PlaylistQueue::takeNext(bool automatic)
{
    if (!isActive()) {
        return QString();
    }
    if (automatic && m_repeat == RepeatMode::One) {
        return current();
    }
    if (m_index + 1 < m_order.size()) {
        ++m_index;
        return current();
    }
    if (m_repeat == RepeatMode::All && !m_order.isEmpty()) {
        m_index = 0;
        return current();
    }
    return QString();
}

QString PlaylistQueue::takePrevious()
{
    if (!isActive()) {
        return QString();
    }
    if (m_index > 0) {
        --m_index;
        return current();
    }
    if (m_repeat == RepeatMode::All && !m_order.isEmpty()) {
        m_index = m_order.size() - 1;
        return current();
    }
    return QString();
}

PlaylistQueue::RepeatMode PlaylistQueue::repeatMode() const
{
    return m_repeat;
}

void PlaylistQueue::setRepeatMode(RepeatMode mode)
{
    m_repeat = mode;
}

bool PlaylistQueue::shuffle() const
{
    return m_shuffle;
}

void PlaylistQueue::setShuffle(bool shuffle, quint32 seed)
{
    if (m_shuffle == shuffle) {
        return;
    }
    m_shuffle = shuffle;
    const int current = currentItemIndex();
    rebuildOrder(current, seed);
}

int PlaylistQueue::currentItemIndex() const
{
    if (!isActive()) {
        return -1;
    }
    return m_order.at(m_index);
}

void PlaylistQueue::rebuildOrder(int currentItem, quint32 seed)
{
    m_order.clear();
    if (m_items.isEmpty()) {
        m_index = -1;
        return;
    }

    for (int i = 0; i < m_items.size(); ++i) {
        m_order.append(i);
    }

    if (m_shuffle) {
        std::mt19937 engine(seed != 0 ? seed : std::random_device{}());
        if (currentItem >= 0 && currentItem < m_items.size()) {
            m_order.removeAll(currentItem);
            std::shuffle(m_order.begin(), m_order.end(), engine);
            m_order.prepend(currentItem);
        } else {
            std::shuffle(m_order.begin(), m_order.end(), engine);
        }
        m_index = currentItem >= 0 ? 0 : -1;
    } else {
        m_index = currentItem >= 0 ? currentItem : -1;
    }
}
