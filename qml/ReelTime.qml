pragma Singleton

import QtQuick

QtObject {
    function formatTicks(ticks) {
        if (!ticks || ticks <= 0) {
            return "0:00"
        }
        return formatSeconds(Math.floor(ticks / 10000000))
    }

    function formatSeconds(totalSeconds) {
        if (!totalSeconds || totalSeconds < 0) {
            totalSeconds = 0
        }
        const seconds = Math.floor(totalSeconds % 60)
        const minutes = Math.floor((totalSeconds / 60) % 60)
        const hours = Math.floor(totalSeconds / 3600)
        const two = (value) => value < 10 ? "0" + value : "" + value
        if (hours > 0) {
            return hours + ":" + two(minutes) + ":" + two(seconds)
        }
        return minutes + ":" + two(seconds)
    }
}
