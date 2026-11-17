#include "core/chapters.h"
#include "core/playbackoptions.h"
#include "core/playbackprofiles.h"

#include <QJsonArray>
#include <QJsonObject>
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
        if (profile.value(QStringLiteral("Name")).toString() != QStringLiteral("Reel")) {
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

    out() << "all playback profile checks passed" << Qt::endl;
    return 0;
}
