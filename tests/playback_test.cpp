#include "core/chapters.h"
#include "core/playlistqueue.h"
#include "core/playbackoptions.h"
#include "core/playbackprofiles.h"
#include "core/playbacksources.h"
#include "core/remotesubtitles.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QSet>
#include <QTextStream>

namespace {

QTextStream &out()
{
    static QTextStream stream(stdout);
    return stream;
}

QTextStream &err()
{
    static QTextStream stream(stderr);
    return stream;
}

void ok(const char *name)
{
    out() << name << ": ok" << Qt::endl;
}

int fail(const char *name, const QString &detail)
{
    err() << name << ": FAIL";
    if (!detail.isEmpty()) {
        err() << " (" << detail << ")";
    }
    err() << Qt::endl;
    return 1;
}

} // namespace

int main()
{
    {
        const QVector<PlaybackQualityPreset> presets = playbackQualityPresets();
        if (presets.isEmpty()) {
            return fail("quality presets", QStringLiteral("empty"));
        }
        if (presets.first().id != QStringLiteral("auto")
            || playbackQualityPreset(QStringLiteral("missing")).id != QStringLiteral("auto")) {
            return fail("quality default", QStringLiteral("auto is not the fallback"));
        }
        if (!isPlaybackQualityId(QStringLiteral("720p-6"))
            || isPlaybackQualityId(QStringLiteral("nope"))) {
            return fail("quality ids", QStringLiteral("validation is wrong"));
        }
        const PlaybackQualityPreset preset = playbackQualityPreset(QStringLiteral("720p-6"));
        if (preset.maxBitrate != 6000000 || preset.maxHeight != 720) {
            return fail("quality limits", QStringLiteral("720p preset is wrong"));
        }
        const QVariantList options = playbackQualityOptions();
        if (options.size() != presets.size()
            || options.first().toMap().value(QStringLiteral("value")).toString()
                != QStringLiteral("auto")) {
            return fail("quality options", QStringLiteral("QML options are wrong"));
        }
        ok("quality presets");
    }

    {
        const QJsonObject profile =
            buildDeviceProfile(QStringLiteral("auto"), false);
        if (profile.value(QStringLiteral("Name")).toString() != QStringLiteral("Rilfin")) {
            return fail("device profile", QStringLiteral("missing name"));
        }
        if (!profile.value(QStringLiteral("DirectPlayProfiles")).isArray()
            || profile.value(QStringLiteral("DirectPlayProfiles")).toArray().isEmpty()) {
            return fail("device profile", QStringLiteral("missing direct play profiles"));
        }
        if (!profile.value(QStringLiteral("TranscodingProfiles")).isArray()
            || profile.value(QStringLiteral("TranscodingProfiles")).toArray().isEmpty()) {
            return fail("device profile", QStringLiteral("missing transcoding profiles"));
        }
        if (profile.value(QStringLiteral("CodecProfiles")).isArray()) {
            return fail("device profile", QStringLiteral("auto should not cap height"));
        }

        bool hlsProfileFound = false;
        for (const QJsonValue &value :
             profile.value(QStringLiteral("TranscodingProfiles")).toArray()) {
            const QJsonObject transcoding = value.toObject();
            if (transcoding.value(QStringLiteral("Protocol")).toString()
                    == QStringLiteral("hls")
                && transcoding.value(QStringLiteral("VideoCodec")).toString()
                    == QStringLiteral("h264")) {
                hlsProfileFound = true;
            }
        }
        if (!hlsProfileFound) {
            return fail("device profile", QStringLiteral("missing HLS H.264 profile"));
        }
        ok("device profile auto");
    }

    {
        const QJsonObject profile =
            buildDeviceProfile(QStringLiteral("720p-6"), false);
        if (profile.value(QStringLiteral("MaxStreamingBitrate")).toInt() != 6000000) {
            return fail("quality profile", QStringLiteral("bitrate cap missing"));
        }
        const QJsonArray codecProfiles =
            profile.value(QStringLiteral("CodecProfiles")).toArray();
        if (codecProfiles.isEmpty()) {
            return fail("quality profile", QStringLiteral("height cap missing"));
        }
        const QJsonArray conditions =
            codecProfiles.first().toObject().value(QStringLiteral("Conditions")).toArray();
        if (conditions.isEmpty()
            || conditions.first().toObject().value(QStringLiteral("Property")).toString()
                != QStringLiteral("Height")
            || conditions.first().toObject().value(QStringLiteral("Value")).toString()
                != QStringLiteral("720")) {
            return fail("quality profile", QStringLiteral("height condition is wrong"));
        }
        ok("quality profile");
    }

    {
        const QJsonObject profile =
            buildDeviceProfile(QStringLiteral("auto"), true);
        if (profile.contains(QStringLiteral("TranscodingProfiles"))) {
            return fail("direct only profile", QStringLiteral("still offers transcoding"));
        }
        const QJsonObject request =
            buildPlaybackInfoRequest(QStringLiteral("user"), QStringLiteral("auto"), 0, true);
        if (request.value(QStringLiteral("EnableTranscoding")).toBool(true)
            || request.value(QStringLiteral("EnableDirectStream")).toBool(true)
            || !request.value(QStringLiteral("EnableDirectPlay")).toBool(false)) {
            return fail("direct only request", QStringLiteral("flags are wrong"));
        }
        ok("direct only profile");
    }

    {
        const QString server = QStringLiteral("http://localhost:8096");
        const QString resolved = resolveTranscodingUrl(
            server,
            QStringLiteral("/videos/item/master.m3u8?api_key=SECRET"
                           "&playSessionId=abc&transcodeReasons=VideoCodecNotSupported"));
        if (!resolved.startsWith(QStringLiteral("http://localhost:8096/videos/item/master.m3u8"))) {
            return fail("transcode url", resolved);
        }
        if (resolved.contains(QStringLiteral("SECRET"))
            || resolved.contains(QStringLiteral("api_key"), Qt::CaseInsensitive)) {
            return fail("transcode url", QStringLiteral("token leaked into the URL"));
        }
        if (!resolved.contains(QStringLiteral("playSessionId=abc"))
            || !resolved.contains(QStringLiteral("transcodeReasons=VideoCodecNotSupported"))) {
            return fail("transcode url", QStringLiteral("query was not preserved"));
        }

        const QString based = resolveTranscodingUrl(
            QStringLiteral("https://example.test/jellyfin"),
            QStringLiteral("/videos/item/master.m3u8?ApiKey=SECRET"));
        if (!based.startsWith(QStringLiteral("https://example.test/jellyfin/videos/item/"))) {
            return fail("transcode base path", based);
        }
        if (based.contains(QStringLiteral("SECRET"))) {
            return fail("transcode base path", QStringLiteral("token leaked"));
        }
        ok("transcode url");
    }

    {
        if (playbackMethodForSource(true, true, true, false)
                != QStringLiteral("DirectPlay")
            || playbackMethodForSource(false, true, true, false)
                != QStringLiteral("DirectStream")
            || playbackMethodForSource(false, false, true, false)
                != QStringLiteral("Transcode")
            || !playbackMethodForSource(false, false, false, false).isEmpty()
            || !playbackMethodForSource(false, true, true, true).isEmpty()) {
            return fail("playback method", QStringLiteral("selection is wrong"));
        }
        ok("playback method");
    }


    {
        if (audioSpdifValue() != QStringLiteral("ac3,eac3,dts,dts-hd,truehd")) {
            return fail("audio passthrough", audioSpdifValue());
        }
        ok("audio passthrough option");
    }

    {
        if (defaultHdrToneMappingId() != QStringLiteral("auto")
            || !isHdrToneMappingId(QStringLiteral("bt.2390"))
            || isHdrToneMappingId(QStringLiteral("nope"))
            || hdrToneMappingValue(QStringLiteral("bar")) != QStringLiteral("auto")
            || hdrComputePeakValue(QStringLiteral("auto")) != QStringLiteral("auto")
            || hdrComputePeakValue(QStringLiteral("clip")) != QStringLiteral("no")
            || hdrComputePeakValue(QStringLiteral("mobius")) != QStringLiteral("yes")) {
            return fail("hdr tone mapping", QStringLiteral("mapping is wrong"));
        }
        const QVariantList options = hdrToneMappingOptions();
        if (options.size() != 6
            || options.first().toMap().value(QStringLiteral("value")).toString()
                != QStringLiteral("auto")) {
            return fail("hdr tone mapping options", QStringLiteral("options are wrong"));
        }
        ok("hdr tone mapping options");
    }

    {
        if (!isHdrRangeType(QStringLiteral("HDR10"))
            || !isHdrRangeType(QStringLiteral("HDR10Plus"))
            || !isHdrRangeType(QStringLiteral("HLG"))
            || !isHdrRangeType(QStringLiteral("DOVIWithHDR10"))
            || isHdrRangeType(QStringLiteral("SDR"))
            || isHdrRangeType(QStringLiteral("Unknown"))) {
            return fail("hdr detection", QStringLiteral("range detection is wrong"));
        }

        QJsonArray streams;
        QJsonObject video;
        video.insert(QStringLiteral("Type"), QStringLiteral("Video"));
        video.insert(QStringLiteral("VideoRange"), QStringLiteral("HDR"));
        video.insert(QStringLiteral("VideoRangeType"), QStringLiteral("HDR10"));
        streams.append(video);
        const VideoRangeInfo info = detectVideoRange(streams);
        if (!info.hdr || info.range != QStringLiteral("HDR")
            || info.rangeType != QStringLiteral("HDR10")
            || hdrRangeLabel(info.rangeType) != QStringLiteral("HDR10")) {
            return fail("hdr stream detection", QStringLiteral("stream detection is wrong"));
        }
        ok("hdr detection");
    }

    {
        if (defaultAspectMode() != QStringLiteral("auto")
            || aspectOverrideValue(QStringLiteral("auto")) != QStringLiteral("-2")
            || aspectOverrideValue(QStringLiteral("4:3")) != QStringLiteral("4:3")
            || aspectOverrideValue(QStringLiteral("2.35:1")) != QStringLiteral("2.35:1")
            || !isAspectMode(QStringLiteral("16:9"))
            || isAspectMode(QStringLiteral("stretch"))) {
            return fail("aspect modes", QStringLiteral("mapping is wrong"));
        }
        if (aspectModeOptions().size() != 4) {
            return fail("aspect options", QStringLiteral("expected four modes"));
        }
        ok("aspect modes");
    }

    {
        if (!qFuzzyCompare(clampPlaybackSpeed(0.1), 0.5)
            || !qFuzzyCompare(clampPlaybackSpeed(10.0), 2.0)
            || !qFuzzyCompare(clampPlaybackSpeed(1.0), 1.0)
            || !qFuzzyCompare(steppedPlaybackSpeed(1.0, 1), 1.25)
            || !qFuzzyCompare(steppedPlaybackSpeed(1.0, -1), 0.75)
            || playbackSpeedLabel(1.0) != QStringLiteral("1×")) {
            return fail("playback speed", QStringLiteral("clamping or stepping is wrong"));
        }
        if (playbackSpeedOptions().size() != 7) {
            return fail("playback speed options", QStringLiteral("expected seven speeds"));
        }
        ok("playback speed");
    }


    {
        if (defaultSubtitleSize() != QStringLiteral("normal")
            || !qFuzzyCompare(subtitleScaleValue(QStringLiteral("small")), 0.8)
            || !qFuzzyCompare(subtitleScaleValue(QStringLiteral("large")), 1.25)
            || subtitleSizeLabel(QStringLiteral("nope")) != QStringLiteral("Normal")
            || subtitleSizeOptions().size() != 3) {
            return fail("subtitle size", QStringLiteral("mapping is wrong"));
        }
        if (defaultSubtitleBackground() != QStringLiteral("translucent")
            || subtitleBackgroundValue(QStringLiteral("none")) != QStringLiteral("#00000000")
            || subtitleBackgroundValue(QStringLiteral("solid")) != QStringLiteral("#FF000000")
            || subtitleBackgroundLabel(QStringLiteral("translucent"))
                != QStringLiteral("Translucent")
            || subtitleBackgroundOptions().size() != 3) {
            return fail("subtitle background", QStringLiteral("mapping is wrong"));
        }
        if (defaultSubtitlePosition() != QStringLiteral("bottom")
            || subtitlePositionValue(QStringLiteral("bottom")) != 100
            || subtitlePositionValue(QStringLiteral("raised")) != 88
            || subtitlePositionLabel(QStringLiteral("raised")) != QStringLiteral("Raised")
            || subtitlePositionOptions().size() != 2) {
            return fail("subtitle position", QStringLiteral("mapping is wrong"));
        }
        ok("subtitle style");
    }

    {
        if (!qFuzzyCompare(clampSubtitleDelay(-1000.0), -300.0)
            || !qFuzzyCompare(clampSubtitleDelay(1000.0), 300.0)
            || !qFuzzyCompare(clampSubtitleDelay(12.345), 12.345)
            || !qFuzzyCompare(steppedSubtitleDelay(29.9, 0.1), 30.0)
            || !qFuzzyCompare(steppedSubtitleDelay(0.04, 0.1), 0.1)
            || subtitleDelayLabel(1.24) != QStringLiteral("+1.2 s")
            || subtitleDelayLabel(-0.1) != QStringLiteral("-0.1 s")
            || subtitleDelayLabel(0.0) != QStringLiteral("0.0 s")) {
            return fail("subtitle delay", QStringLiteral("clamping or labels are wrong"));
        }
        if (!qFuzzyCompare(defaultSubtitleSpeed(), 1.0)
            || !qFuzzyCompare(clampSubtitleSpeed(0.1), 0.5)
            || !qFuzzyCompare(clampSubtitleSpeed(3.0), 2.0)
            || !qFuzzyCompare(steppedSubtitleSpeed(1.0, 1), 1.01)
            || !qFuzzyCompare(steppedSubtitleSpeed(1.0, -1), 0.99)
            || subtitleSpeedLabel(1.01) != QStringLiteral("1.01×")) {
            return fail("subtitle speed", QStringLiteral("clamping or labels are wrong"));
        }
        ok("subtitle timing");
    }

    {
        if (!languageMatchesTrack(QStringLiteral("en"), QStringLiteral("CR_English"),
                                  QStringLiteral("eng"))
            || !languageMatchesTrack(QStringLiteral("ja"), QString(),
                                     QStringLiteral("jpn"))
            || !languageMatchesTrack(QStringLiteral(""), QStringLiteral("English"),
                                     QStringLiteral("eng"))
            || languageMatchesTrack(QStringLiteral("fr"), QStringLiteral("CR_French"),
                                    QStringLiteral("eng"))
            || languageMatchesTrack(QString(), QString(), QString())) {
            return fail("subtitle language match", QStringLiteral("aliases do not match"));
        }
        if (normalizeSubtitleLanguage(QStringLiteral("en")) != QStringLiteral("eng")
            || normalizeSubtitleLanguage(QStringLiteral("ENG"))
                != QStringLiteral("eng")
            || normalizeSubtitleLanguage(QStringLiteral(" English "))
                != QStringLiteral("eng")
            || normalizeSubtitleLanguage(QStringLiteral("ja"))
                != QStringLiteral("jpn")
            || normalizeSubtitleLanguage(QStringLiteral("fra"))
                != QStringLiteral("fre")
            || normalizeSubtitleLanguage(QStringLiteral("tam"))
                != QStringLiteral("tam")
            || normalizeSubtitleLanguage(QStringLiteral("pt-BR"))
                != QStringLiteral("por")
            || !normalizeSubtitleLanguage(QStringLiteral("klingon")).isEmpty()
            || subtitleLanguageLabel(QStringLiteral("eng")) != QStringLiteral("English")) {
            return fail("subtitle language", QStringLiteral("normalization is wrong"));
        }

        QJsonObject low;
        low.insert(QStringLiteral("Id"), QStringLiteral("low"));
        low.insert(QStringLiteral("ProviderName"), QStringLiteral("Open Subtitles"));
        low.insert(QStringLiteral("Name"), QStringLiteral("Black.Clover.S02E08.srt"));
        low.insert(QStringLiteral("Format"), QStringLiteral("srt"));
        low.insert(QStringLiteral("ThreeLetterISOLanguageName"), QStringLiteral("eng"));
        low.insert(QStringLiteral("CommunityRating"), 4.0);
        low.insert(QStringLiteral("DownloadCount"), 10);

        QJsonObject exact;
        exact.insert(QStringLiteral("Id"), QStringLiteral("exact"));
        exact.insert(QStringLiteral("ProviderName"), QStringLiteral("Open Subtitles"));
        exact.insert(QStringLiteral("Name"), QStringLiteral("Black.Clover.S02E08.OhNo"));
        exact.insert(QStringLiteral("Format"), QStringLiteral("srt"));
        exact.insert(QStringLiteral("ThreeLetterISOLanguageName"), QStringLiteral("en"));
        exact.insert(QStringLiteral("FrameRate"), 23.976);
        exact.insert(QStringLiteral("IsHashMatch"), true);
        exact.insert(QStringLiteral("CommunityRating"), 1.0);
        exact.insert(QStringLiteral("DownloadCount"), 2);

        QJsonArray items;
        items.append(low);
        items.append(exact);
        const QVariantList parsed = parseRemoteSubtitles(items);
        if (parsed.size() != 2) {
            return fail("remote subtitle parse", QStringLiteral("wrong result count"));
        }
        const QVariantMap first = parsed.at(0).toMap();
        const QVariantMap second = parsed.at(1).toMap();
        if (first.value(QStringLiteral("id")).toString() != QStringLiteral("exact")
            || !first.value(QStringLiteral("hashMatch")).toBool()
            || first.value(QStringLiteral("language")).toString() != QStringLiteral("eng")
            || first.value(QStringLiteral("languageLabel")).toString()
                != QStringLiteral("English")
            || !first.value(QStringLiteral("label")).toString().contains(
                QStringLiteral("hash match"))
            || !first.value(QStringLiteral("label")).toString().contains(
                QStringLiteral("23.98 fps"))
            || second.value(QStringLiteral("id")).toString() != QStringLiteral("low")) {
            return fail("remote subtitle parse", QStringLiteral("sorting or labels are wrong"));
        }
        ok("remote subtitle parse");
    }

    {
        QJsonArray chapterArray;
        QJsonObject second;
        second.insert(QStringLiteral("StartPositionTicks"), 300000000);
        second.insert(QStringLiteral("Name"), QStringLiteral("Second"));
        chapterArray.append(second);
        QJsonObject first;
        first.insert(QStringLiteral("StartPositionTicks"), 0);
        first.insert(QStringLiteral("Name"), QStringLiteral("First"));
        first.insert(QStringLiteral("ImageTag"), QStringLiteral("tag"));
        chapterArray.append(first);
        QJsonObject item;
        item.insert(QStringLiteral("Chapters"), chapterArray);

        const QVector<VideoChapter> chapters = parseChapters(item);
        if (chapters.size() != 2
            || chapters.at(0).name != QStringLiteral("First")
            || chapters.at(1).startTicks != 300000000
            || chapters.at(1).imageTag != QString()) {
            return fail("chapter parsing", QStringLiteral("wrong chapters"));
        }
        if (chapterIndexAt(chapters, 0) != 0
            || chapterIndexAt(chapters, 299999999) != 0
            || chapterIndexAt(chapters, 300000000) != 1
            || chapterIndexAt(QVector<VideoChapter>{}, 5) != -1) {
            return fail("chapter index", QStringLiteral("wrong index"));
        }
        ok("chapter parsing");
    }


    {
        if (defaultTimeDisplay() != QStringLiteral("endsAt")
            || !isTimeDisplay(QStringLiteral("remaining"))
            || !isTimeDisplay(QStringLiteral("total"))
            || isTimeDisplay(QStringLiteral("nope"))
            || normalizeTimeDisplay(QStringLiteral("Remaining")) != QStringLiteral("remaining")
            || timeDisplayLabel(QStringLiteral("endsAt")) != QStringLiteral("Ends at")
            || nextTimeDisplay(QStringLiteral("endsAt")) != QStringLiteral("remaining")
            || nextTimeDisplay(QStringLiteral("remaining")) != QStringLiteral("total")
            || nextTimeDisplay(QStringLiteral("total")) != QStringLiteral("endsAt")
            || timeDisplayOptions().size() != 3) {
            return fail("time display", QStringLiteral("mapping is wrong"));
        }
        ok("time display");
    }


    {
        MediaSourceInfo source;
        source.id = QStringLiteral("source-a");
        source.name = QStringLiteral("1080p");
        source.container = QStringLiteral("mkv");
        source.width = 1920;
        source.height = 1080;
        source.bitrate = 8000000;
        const QString label = mediaSourceLabel(source, 0);
        if (!label.contains(QStringLiteral("1080p"))
            || !label.contains(QStringLiteral("1920×1080"))
            || !label.contains(QStringLiteral("MKV"))
            || !label.contains(QStringLiteral("8.0 Mbps"))) {
            return fail("media source label", label);
        }

        const MediaSourceInfo empty;
        if (mediaSourceLabel(empty, 1) != QStringLiteral("Source 2")) {
            return fail("media source fallback", mediaSourceLabel(empty, 1));
        }

        const QVector<MediaSourceInfo> sources{ source, empty };
        if (mediaSourceIndexForId(sources, QStringLiteral("source-a")) != 0
            || mediaSourceIndexForId(sources, QStringLiteral("missing")) != -1
            || mediaSourceIndexForId(sources, QString()) != -1) {
            return fail("media source selection", QStringLiteral("index lookup is wrong"));
        }
        ok("media source labels and selection");
    }

    {
        if (upNextLeadSeconds() != 20
            || shouldPromptUpNext(1000.0, 1010.0, false)
            || !shouldPromptUpNext(1000.0, 1010.0, true)
            || !shouldPromptUpNext(1000.0, 1020.0, true)
            || shouldPromptUpNext(990.0, 1020.0, true)
            || shouldPromptUpNext(5.0, 0.0, true)
            || shouldPromptUpNext(-1.0, 20.0, true)) {
            return fail("up next prompt", QStringLiteral("threshold is wrong"));
        }
        ok("up next prompt threshold");
    }

    {
        PlaylistQueue queue;
        if (queue.isActive() || queue.hasNext() || queue.hasPrevious()) {
            return fail("playlist queue empty", QStringLiteral("empty queue is active"));
        }
        queue.setItems({ QStringLiteral("a"), QString(), QStringLiteral("b"),
                         QStringLiteral("c") }, 0);
        if (queue.size() != 3 || queue.index() != 0
            || queue.current() != QStringLiteral("a")
            || !queue.hasNext() || queue.hasPrevious()
            || queue.peekNext() != QStringLiteral("b")) {
            return fail("playlist queue start", QStringLiteral("wrong start state"));
        }
        if (queue.takeNext() != QStringLiteral("b") || queue.index() != 1
            || queue.current() != QStringLiteral("b")) {
            return fail("playlist queue next", QStringLiteral("next did not advance"));
        }
        if (queue.takePrevious() != QStringLiteral("a") || queue.index() != 0) {
            return fail("playlist queue previous", QStringLiteral("previous did not retreat"));
        }
        queue.setItems({ QStringLiteral("a"), QStringLiteral("b") }, 9);
        if (queue.index() != 1 || queue.hasNext()
            || queue.takeNext() != QString() || queue.takePrevious() != QStringLiteral("a")) {
            return fail("playlist queue clamp", QStringLiteral("index was not clamped"));
        }
        queue.clear();
        if (queue.isActive() || queue.size() != 0) {
            return fail("playlist queue clear", QStringLiteral("clear failed"));
        }
        ok("playlist queue");
    }

    {
        PlaylistQueue queue;
        queue.setItems({ QStringLiteral("a"), QStringLiteral("b") }, 0);
        queue.setRepeatMode(PlaylistQueue::RepeatMode::One);
        if (!queue.hasNext(true) || queue.peekNext(true) != QStringLiteral("a")
            || queue.takeNext(true) != QStringLiteral("a")
            || queue.current() != QStringLiteral("a")
            || queue.takeNext() != QStringLiteral("b")) {
            return fail("queue repeat one", QStringLiteral("repeat one is wrong"));
        }
        queue.setRepeatMode(PlaylistQueue::RepeatMode::All);
        if (!queue.hasNext() || queue.takeNext() != QStringLiteral("a")) {
            return fail("queue repeat all", QStringLiteral("repeat all did not wrap"));
        }
        queue.setRepeatMode(PlaylistQueue::RepeatMode::Off);
        if (!queue.hasNext() || queue.takeNext() != QStringLiteral("b")
            || queue.hasNext()) {
            return fail("queue repeat off", QStringLiteral("repeat off did not stop at the end"));
        }
        ok("queue repeat modes");
    }

    {
        PlaylistQueue queue;
        queue.setItems({ QStringLiteral("a"), QStringLiteral("b"),
                         QStringLiteral("c"), QStringLiteral("d") }, 1);
        queue.setShuffle(true, 1234);
        if (queue.size() != 4 || queue.current() != QStringLiteral("b")) {
            return fail("queue shuffle start", QStringLiteral("current item changed"));
        }
        QSet<QString> seen;
        seen.insert(queue.current());
        while (queue.hasNext()) {
            seen.insert(queue.takeNext());
        }
        if (seen.size() != 4) {
            return fail("queue shuffle order", QStringLiteral("items were duplicated or lost"));
        }
        const QString current = queue.current();
        queue.setShuffle(false);
        if (queue.current() != current) {
            return fail("queue shuffle restore", QStringLiteral("current item changed"));
        }
        ok("queue shuffle");
    }

    out() << "all playback profile checks passed" << Qt::endl;
    return 0;
}
