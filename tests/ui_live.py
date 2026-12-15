#!/usr/bin/env python3
"""Drive Rilfin through its in-app control channel for live UI checks.

Requires RILFIN_TEST_USER / RILFIN_TEST_PASS and a built binary (default:
result/bin/rilfin). Every launch uses a fresh temporary XDG config/cache and
logs out through the control channel in a finally block.
"""

from __future__ import annotations

import argparse
import json
import os
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

from rilfinctl import (RilfinControl, RilfinControlError, test_credentials,
                       test_environment, test_root)

ROOT = Path(__file__).resolve().parent.parent
DEFAULT_BINARY = ROOT / "result/bin/rilfin"
TEST_APP_ID = "rilfin-test"
TEST_WORKSPACE = 9
FAILURES: list[str] = []


def hypr_clients() -> list[dict]:
    try:
        result = subprocess.run(["hyprctl", "clients", "-j"], capture_output=True,
                                text=True, timeout=10)
        if result.returncode != 0:
            return []
        data = json.loads(result.stdout)
        return data if isinstance(data, list) else []
    except (OSError, ValueError, subprocess.SubprocessError):
        return []


def find_test_client(pid: int) -> dict | None:
    for client in hypr_clients():
        if client.get("pid") == pid and client.get("class") == TEST_APP_ID:
            return client
    return None


def place_on_test_workspace(pid: int) -> bool:
    """Find the test window and move it to workspace 9 without focusing it."""
    deadline = time.time() + 5
    client = None
    while time.time() < deadline:
        client = find_test_client(pid)
        if client is not None:
            break
        time.sleep(0.1)
    if client is None:
        return False

    address = client.get("address", "")
    if not address:
        return False
    for _ in range(5):
        subprocess.run(
            ["hyprctl", "dispatch",
             f'hl.dsp.window.move({{window="address:{address}", workspace={TEST_WORKSPACE}}})'],
            capture_output=True)
        time.sleep(0.3)
        client = find_test_client(pid)
        if client is not None and client.get("workspace", {}).get("id") == TEST_WORKSPACE:
            return True
    return False


def check(name: str, condition: object, detail: object = None) -> None:
    ok = bool(condition)
    suffix = f" {detail}" if detail is not None else ""
    print(("PASS " if ok else "FAIL ") + name + suffix)
    if not ok:
        FAILURES.append(name)


class RilfinApp:
    def __init__(self, binary: Path, extra_env: dict[str, str] | None = None,
                 config: dict | None = None):
        user, password = test_credentials()
        if not user or not password:
            raise SystemExit("RILFIN_TEST_USER and RILFIN_TEST_PASS must be set")
        if not binary.exists():
            raise SystemExit(f"rilfin binary not found: {binary}")

        self.root = Path(tempfile.mkdtemp(prefix="rilfin-ui.", dir=test_root()))
        env = test_environment()
        env["RILFIN_TEST_DIR"] = str(self.root)
        env["XDG_CONFIG_HOME"] = str(self.root / "config")
        env["XDG_CACHE_HOME"] = str(self.root / "cache")
        env.pop("DISPLAY", None)
        env["QT_ASSUME_STDERR_HAS_CONSOLE"] = "1"
        if extra_env:
            env.update(extra_env)
        if config is not None:
            config_dir = self.root / "config" / "rilfin"
            config_dir.mkdir(parents=True)
            config_path = config_dir / "config.json"
            config_path.write_text(json.dumps(config))
            config_path.chmod(0o600)
        self.log_path = self.root / "rilfin.log"
        self.log = open(self.log_path, "wb")
        self.proc = subprocess.Popen(
            [str(binary)], env=env, stdout=self.log, stderr=subprocess.STDOUT,
            stdin=subprocess.DEVNULL, start_new_session=True)
        self.ctl = RilfinControl(
            self.proc.pid,
            socket_override=self.root / "run" / f"rilfin-test-{self.proc.pid}.sock")
        self.ctl.wait_until_ready(30)
        if not place_on_test_workspace(self.proc.pid):
            self._abort("could not move the rilfin-test window to workspace "
                        f"{TEST_WORKSPACE}")
        self.ctl.login(user, password)
        self.ctl.wait_for(lambda s: s["auth"]["authenticated"], 30, 0.5,
                          "authentication")

    def _abort(self, message: str) -> None:
        try:
            self.ctl.logout()
        except Exception:  # noqa: BLE001 - teardown must continue
            pass
        self.proc.terminate()
        try:
            self.proc.wait(5)
        except subprocess.TimeoutExpired:
            self.proc.kill()
        self.log.close()
        shutil.rmtree(self.root, ignore_errors=True)
        raise SystemExit(message)

    def log_text(self) -> str:
        self.log.flush()
        return self.log_path.read_text(errors="replace")

    def shot(self, name: str) -> str:
        path = self.ctl.screenshot(name)
        print("SHOT", path)
        return path

    def close(self) -> None:
        try:
            self.ctl.logout()
        except Exception as error:  # noqa: BLE001 - teardown must continue
            print("logout failed:", error)
        time.sleep(0.5)
        self.proc.terminate()
        try:
            self.proc.wait(10)
        except subprocess.TimeoutExpired:
            self.proc.kill()
        self.log.close()
        shutil.rmtree(self.root, ignore_errors=True)


def server_config(app: RilfinApp) -> dict:
    path = app.root / "config/rilfin/config.json"
    return json.loads(path.read_text()) if path.exists() else {}


def server_items(app: RilfinApp, params: dict) -> list[dict]:
    import urllib.parse
    import urllib.request

    config = server_config(app)
    server = config.get("serverUrl", "http://localhost:8096").rstrip("/")
    device_id = config.get("deviceId", "rilfin-test")
    token = config.get("accessToken", "")
    query = urllib.parse.urlencode(params)
    request = urllib.request.Request(
        f"{server}/Items?{query}",
        headers={
            "Authorization": (
                'MediaBrowser Client="Rilfin", Device="Rilfin test", '
                f'DeviceId="{device_id}", Version="0.1.0", Token="{token}"'
            )
        })
    with urllib.request.urlopen(request, timeout=20) as response:
        return json.loads(response.read().decode()).get("Items", [])




def server_call(app: RilfinApp, path: str, method: str) -> bool:
    import urllib.request

    config = server_config(app)
    server = config.get("serverUrl", "http://localhost:8096").rstrip("/")
    device_id = config.get("deviceId", "rilfin-test")
    token = config.get("accessToken", "")
    request = urllib.request.Request(
        server + path, method=method,
        data=b"" if method == "POST" else None,
        headers={
            "Authorization": (
                'MediaBrowser Client="Rilfin", Device="Rilfin test", '
                f'DeviceId="{device_id}", Version="0.1.0", Token="{token}"'
            )
        })
    try:
        with urllib.request.urlopen(request, timeout=20):
            return True
    except Exception:  # noqa: BLE001 - the test reports the failure
        return False


def server_delete_item(app: RilfinApp, item_id: str) -> None:
    import urllib.request

    config = server_config(app)
    server = config.get("serverUrl", "http://localhost:8096").rstrip("/")
    device_id = config.get("deviceId", "rilfin-test")
    token = config.get("accessToken", "")
    request = urllib.request.Request(
        f"{server}/Items/{item_id}", method="DELETE",
        headers={
            "Authorization": (
                'MediaBrowser Client="Rilfin", Device="Rilfin test", '
                f'DeviceId="{device_id}", Version="0.1.0", Token="{token}"'
            )
        })
    try:
        with urllib.request.urlopen(request, timeout=20):
            pass
    except Exception:  # noqa: BLE001 - cleanup is best effort
        pass


def find_chapter_item(app: RilfinApp, minimum: int = 2) -> tuple[str, int] | None:
    config = server_config(app)
    items = server_items(app, {
        "userId": config.get("userId", ""),
        "includeItemTypes": "Movie,Episode",
        "recursive": "true",
        "limit": "500",
        "fields": "Chapters",
        "enableImages": "false",
    })
    for item in items:
        count = len(item.get("Chapters") or [])
        if count >= minimum:
            return item["Id"], count
    return None


def find_episode_with_neighbors(app: RilfinApp) -> tuple[str, str, str] | None:
    config = server_config(app)
    items = server_items(app, {
        "userId": config.get("userId", ""),
        "includeItemTypes": "Episode",
        "recursive": "true",
        "limit": "1000",
        "fields": "SeriesId,IndexNumber,ParentIndexNumber",
        "enableImages": "false",
    })
    series: dict[str, list[dict]] = {}
    for item in items:
        series.setdefault(item.get("SeriesId", ""), []).append(item)
    for episodes in series.values():
        if len(episodes) < 3:
            continue
        ordered = sorted(episodes, key=lambda item: (
            item.get("ParentIndexNumber") or 0, item.get("IndexNumber") or 0))
        return ordered[1]["Id"], ordered[0]["Id"], ordered[2]["Id"]
    return None


def find_episode_with_external_english(app: RilfinApp) -> tuple[str, str] | None:
    config = server_config(app)
    items = server_items(app, {
        "userId": config.get("userId", ""),
        "includeItemTypes": "Episode",
        "recursive": "true",
        "limit": "1000",
        "fields": "MediaStreams,SeriesName,IndexNumber,ParentIndexNumber",
        "enableImages": "false",
    })
    for item in items:
        for stream in item.get("MediaStreams") or []:
            if (stream.get("Type") == "Subtitle"
                    and (stream.get("Language") or "").lower().startswith("en")
                    and stream.get("IsExternal")):
                return item["Id"], item.get("Name") or ""
    return None


def find_movie_ids(app: RilfinApp, minimum: int = 1) -> list[str]:
    config = server_config(app)
    items = server_items(app, {
        "userId": config.get("userId", ""),
        "includeItemTypes": "Movie",
        "recursive": "true",
        "limit": str(max(minimum, 10)),
        "enableImages": "false",
    })
    return [item["Id"] for item in items if item.get("Id")][:max(minimum, 1)]


def find_hdr_item(app: RilfinApp) -> tuple[str, str] | None:
    config = server_config(app)
    items = server_items(app, {
        "userId": config.get("userId", ""),
        "includeItemTypes": "Movie,Episode",
        "recursive": "true",
        "limit": "500",
        "fields": "MediaSources",
        "enableImages": "false",
    })
    for item in items:
        for source in item.get("MediaSources", []):
            for stream in source.get("MediaStreams", []):
                if stream.get("Type") != "Video":
                    continue
                range_type = (stream.get("VideoRangeType") or "").upper()
                if (range_type.startswith("HDR") or "DOVI" in range_type
                        or range_type == "HLG"):
                    return item["Id"], range_type
    return None


def item_rect(app: RilfinApp, object_name: str) -> dict | None:
    reply = app.ctl.send(f"rect {object_name}", timeout=10.0)
    return reply if reply.get("ok") else None


def check_menu_alignment(app: RilfinApp, label: str, button: str, menu: str) -> None:
    app.ctl.click(button)
    time.sleep(0.35)
    anchor = item_rect(app, button)
    rect = item_rect(app, menu)
    check(f"{label} menu is visible", bool(rect and rect.get("visible")), rect)
    if not anchor or not rect:
        return
    anchor_center = anchor["x"] + anchor["width"] / 2
    menu_center = rect["x"] + rect["width"] / 2
    check(f"{label} menu aligns with its button", abs(anchor_center - menu_center) < 48,
          (anchor_center, menu_center, anchor, rect))
    check(f"{label} menu opens above the controls", rect["y"] < anchor["y"],
          (rect["y"], anchor["y"]))
    app.ctl.key("Escape")
    time.sleep(0.2)


def wait_home(app: RilfinApp, seconds: float = 12.0) -> dict:
    time.sleep(seconds)
    return app.ctl.state()


def close_player(app: RilfinApp, timeout: float = 20.0) -> dict:
    app.ctl.hover("playerOverlay")
    time.sleep(0.3)
    app.ctl.click("backButton")
    return app.ctl.wait_for(lambda s: not s["player"]["active"], timeout,
                            description="player closed")


def open_hero_detail(app: RilfinApp, timeout: float = 20.0) -> dict:
    deadline = time.time() + timeout
    while time.time() < deadline:
        app.ctl.click("heroPlayButton")
        try:
            return app.ctl.wait_for(
                lambda s: s["detailVisible"] and s["detailPlayLabel"], 5,
                description="hero detail")
        except RilfinControlError:
            time.sleep(0.5)
    raise RilfinControlError("hero button did not open Detail")


def ratings_section(app: RilfinApp) -> None:
    wait_home(app, 10)
    state = open_hero_detail(app)
    original = state.get("detailRatingState", "none")
    if original != "none":
        app.ctl.click("detailLikeButton" if original == "like" else "detailDislikeButton")
        app.ctl.wait_for(lambda s: s["detailRatingState"] == "none", 15,
                         description="rating reset")

    app.ctl.click("detailLikeButton")
    state = app.ctl.wait_for(lambda s: s["detailRatingState"] == "like", 15,
                             description="like")
    check("like updates Detail", state["detailRatingState"] == "like",
          state["detailRatingState"])
    app.ctl.click("detailDislikeButton")
    state = app.ctl.wait_for(lambda s: s["detailRatingState"] == "dislike", 15,
                             description="dislike")
    check("dislike updates Detail", state["detailRatingState"] == "dislike",
          state["detailRatingState"])
    app.ctl.click("detailDislikeButton")
    app.ctl.wait_for(lambda s: s["detailRatingState"] == "none", 15,
                     description="rating cleared")
    check("clicking the active rating clears it",
          app.ctl.state()["detailRatingState"] == "none")
    app.shot("m10-detail-ratings.png")

    if original != "none":
        app.ctl.click("detailLikeButton" if original == "like" else "detailDislikeButton")
        app.ctl.wait_for(lambda s: s["detailRatingState"] == original, 15,
                         description="rating restored")

    app.ctl.resize(960, 1056)
    time.sleep(1.5)
    state = app.ctl.state()
    like_rect = item_rect(app, "detailLikeButton")
    dislike_rect = item_rect(app, "detailDislikeButton")
    check("rating buttons fit a narrow detail layout",
          bool(like_rect and dislike_rect
               and like_rect.get("visible") and dislike_rect.get("visible")
               and like_rect["x"] >= 0
               and dislike_rect["x"] + dislike_rect["width"] <= state["width"]),
          (like_rect, dislike_rect, state["width"]))
    app.shot("m10-detail-ratings-960.png")
    app.ctl.resize(1920, 1080)
    time.sleep(0.8)
    app.ctl.key("Escape")
    app.ctl.wait_for(lambda s: not s["detailVisible"], 20,
                     description="rating detail back")

    warnings = [line for line in app.log_text().splitlines()
                if ".qml" in line.lower()
                and ("warning" in line.lower() or "error" in line.lower())]
    check("ratings have no QML warnings", not warnings, warnings)


def filters_section(app: RilfinApp) -> None:
    state = wait_home(app)
    library = next((item for item in state["libraries"] if item["name"] == "English"),
                   state["libraries"][0] if state["libraries"] else None)
    if library is None:
        check("library available for filters", False)
        return
    app.ctl.click("rail-" + library["id"])
    state = app.ctl.wait_for(
        lambda s: s["library"]["id"] == library["id"]
        and s["library"]["itemCount"] > 0
        and len(s["library"].get("availableGenres", [])) > 0,
        30, description="library filters")
    genres = state["library"]["availableGenres"]
    genre = "Drama" if "Drama" in genres else genres[0]
    before_total = state["library"]["totalCount"]

    app.ctl.click("filtersButton")
    state = app.ctl.wait_for(lambda s: s.get("libraryFiltersOpen") is True, 10,
                             description="filter panel")
    panel = item_rect(app, "filterPanel")
    check("filter panel opens", bool(panel and panel.get("visible")), panel)
    app.shot("m10-filters-panel.png")

    app.ctl.click(f"filterGenre-{genre}")
    time.sleep(0.2)
    app.ctl.click("filterApplyButton")
    state = app.ctl.wait_for(
        lambda s: s["library"]["filtersActive"]
        and genre in s["library"]["selectedGenres"]
        and not s["library"]["loading"], 30, description="genre filter applied")
    check("genre filter is applied",
          state["library"]["filtersActive"]
          and state["library"]["activeFilterCount"] >= 1
          and genre in state["library"]["selectedGenres"],
          (state["library"]["activeFilterCount"],
           state["library"]["selectedGenres"]))
    check("genre filter reduces or keeps the result count",
          state["library"]["totalCount"] <= before_total,
          (before_total, state["library"]["totalCount"]))
    app.shot("m10-filters-applied.png")

    app.ctl.click("filtersButton")
    app.ctl.wait_for(lambda s: bool(item_rect(app, "filterPanel")
                                   and item_rect(app, "filterPanel").get("visible")),
                     10, description="filter panel reopen")
    app.ctl.click("filterClearButton")
    state = app.ctl.wait_for(
        lambda s: not s["library"]["filtersActive"]
        and not s["library"]["selectedGenres"]
        and not s["library"]["loading"], 30, description="filters cleared")
    check("clear all restores the library",
          not state["library"]["filtersActive"]
          and state["library"]["totalCount"] >= 0,
          state["library"])

    app.ctl.click("filtersButton")
    app.ctl.wait_for(lambda s: bool(item_rect(app, "filterPanel")
                                   and item_rect(app, "filterPanel").get("visible")),
                     10, description="filter panel for rating")
    app.ctl.click("filterMinRating-8")
    app.ctl.click("filterApplyButton")
    state = app.ctl.wait_for(
        lambda s: abs(s["library"]["minCommunityRating"] - 8.0) < 0.01
        and not s["library"]["loading"], 30, description="minimum rating filter")
    check("minimum rating filter is applied",
          abs(state["library"]["minCommunityRating"] - 8.0) < 0.01,
          state["library"]["minCommunityRating"])
    app.ctl.click("filtersButton")
    app.ctl.wait_for(lambda s: bool(item_rect(app, "filterPanel")
                                   and item_rect(app, "filterPanel").get("visible")),
                     10, description="filter panel clear rating")
    app.ctl.click("filterClearButton")
    app.ctl.wait_for(lambda s: not s["library"]["filtersActive"]
                     and not s["library"]["loading"], 30,
                     description="rating filter cleared")

    app.ctl.click("filtersButton")
    app.ctl.wait_for(lambda s: bool(item_rect(app, "filterPanel")
                                   and item_rect(app, "filterPanel").get("visible")),
                     10, description="filter panel escape")
    app.ctl.key("Escape")
    time.sleep(0.4)
    panel = item_rect(app, "filterPanel")
    check("escape closes the filter panel",
          not panel or not panel.get("visible"), panel)

    app.ctl.resize(960, 1056)
    time.sleep(1.5)
    app.ctl.click("filtersButton")
    time.sleep(0.5)
    panel = item_rect(app, "filterPanel")
    apply_rect = item_rect(app, "filterApplyButton")
    check("narrow filter panel stays inside the window",
          bool(panel and panel.get("visible")
               and panel["x"] >= 0
               and panel["x"] + panel["width"] <= 960
               and apply_rect and apply_rect.get("visible")),
          (panel, apply_rect))
    app.shot("m10-filters-960.png")
    app.ctl.key("Escape")
    app.ctl.resize(1920, 1080)
    time.sleep(0.8)

    warnings = [line for line in app.log_text().splitlines()
                if ".qml" in line.lower()
                and ("warning" in line.lower() or "error" in line.lower())]
    check("filters have no QML warnings", not warnings, warnings)


def library_section(app: RilfinApp) -> None:
    state = wait_home(app)
    libraries = state["libraries"]
    library = next((item for item in libraries if item["name"] == "English"), None)
    if library is None and libraries:
        library = libraries[0]
    check("libraries present", library is not None,
          [(item["name"], item["iconKind"]) for item in libraries])
    if library is None:
        return

    app.ctl.click("rail-" + library["id"])
    state = app.ctl.wait_for(
        lambda s: s["library"]["id"] == library["id"]
        and s["library"]["itemCount"] > 0, 30, description="library load")
    check("library grid loaded", state["library"]["itemCount"] > 0,
          state["library"])
    check("library paging total",
          state["library"]["totalCount"] >= state["library"]["itemCount"],
          (state["library"]["totalCount"], state["library"]["itemCount"]))
    app.shot("phase5-library-full.png")
    app.ctl.resize(960, 1056)
    time.sleep(2)
    app.shot("phase5-library-half.png")
    app.ctl.resize(1920, 1080)
    time.sleep(2)

    app.ctl.click("sortButton")
    time.sleep(0.4)
    app.ctl.click("sort-dateAdded")
    time.sleep(1)
    check("library sort menu",
          app.ctl.state()["library"]["sort"] == "dateAdded")
    app.ctl.click("sortButton")
    time.sleep(0.4)
    app.ctl.click("sort-ascending")
    state = app.ctl.wait_for(
        lambda s: s["library"]["sortDescending"] is False, 10,
        description="ascending sort")
    check("library sort direction", state["library"]["sortDescending"] is False,
          state["library"])
    app.ctl.click("chip-unwatched")
    time.sleep(1)
    check("library filter chip",
          app.ctl.state()["library"]["filter"] == "unwatched")
    app.ctl.click("chip-all")
    time.sleep(1)

    app.ctl.key("Down")
    time.sleep(0.5)
    app.ctl.key("Return")
    app.ctl.wait_for(lambda s: s["detailVisible"], 20, description="library detail")
    app.shot("phase5-library-detail.png")
    app.ctl.key("Escape")
    state = app.ctl.wait_for(lambda s: not s["detailVisible"], 20,
                             description="library back")
    check("library detail back", not state["detailVisible"])
    time.sleep(1)
    app.shot("phase5-library-return.png")


def focus_section(app: RilfinApp) -> None:
    wait_home(app)
    samples = []
    deadline = time.time() + 15
    while time.time() < deadline:
        state = app.ctl.state()
        samples.append((state.get("focus", ""), state.get("homeFocusActive", False)))
        time.sleep(1)
    check("home keeps keyboard focus for 15 s",
          all(sample[0] != "" and sample[1] for sample in samples),
          samples[-3:])

    before = app.ctl.state().get("homeFocusRow", -2)
    app.ctl.key("Down")
    time.sleep(0.4)
    after = app.ctl.state()
    check("arrow keys work without clicking", after.get("homeFocusRow", -1) != before,
          (before, after.get("homeFocusRow")))
    app.ctl.key("Up")
    time.sleep(0.4)
    check("up arrow returns to the hero", app.ctl.state().get("homeFocusRow") == -1,
          app.ctl.state().get("homeFocusRow"))


def mpris_service(app: RilfinApp) -> str:
    return f"org.mpris.MediaPlayer2.rilfin.test.p{app.proc.pid}"


def mpris_get(app: RilfinApp, interface: str, prop: str) -> str:
    result = subprocess.run(
        ["busctl", "--user", "--no-pager", "get-property",
         mpris_service(app), "/org/mpris/MediaPlayer2",
         interface, prop],
        capture_output=True, text=True, timeout=10)
    return result.stdout.strip() if result.returncode == 0 else ""


def mpris_available(app: RilfinApp) -> bool:
    result = subprocess.run(
        ["busctl", "--user", "--no-pager", "status", mpris_service(app)],
        capture_output=True, text=True, timeout=10)
    return result.returncode == 0


def favorites_section(app: RilfinApp) -> None:
    state = wait_home(app)
    initial_count = state.get("favoritesCount", 0)

    state = open_hero_detail(app)
    item_id = state["detailItemId"]
    before = state["detailFavorite"]
    check("detail exposes favorite state", isinstance(before, bool), before)

    # Move Play -> Mark watched -> Favorite and activate with the keyboard.
    app.ctl.key("Right")
    time.sleep(0.2)
    app.ctl.key("Right")
    time.sleep(0.2)
    app.ctl.key("Return")
    state = app.ctl.wait_for(lambda s: s["detailFavorite"] != before, 15,
                             description="favorite toggle")
    after = state["detailFavorite"]
    check("keyboard toggles favorite", after != before, (before, after))
    if after:
        app.shot("phase-m2-detail-favorite.png")
    else:
        # Keep a screenshot of the favorite-on state from the restore pass.
        pass

    expected = initial_count + (1 if after else -1)
    app.ctl.key("Escape")
    app.ctl.wait_for(lambda s: not s["detailVisible"], 20, description="detail back")
    state = app.ctl.wait_for(lambda s: s.get("favoritesCount") == expected, 20,
                             description="favorites row refresh")
    check("favorites row count follows the toggle", state.get("favoritesCount") == expected,
          (initial_count, after, state.get("favoritesCount")))

    if expected > 0:
        app.ctl.send("wheel 0 -1 1")
        time.sleep(0.5)
        app.shot("phase-m2-home-favorites.png")
        app.ctl.send("wheel 0 100 40")
        time.sleep(0.5)

    app.ctl.click("heroPlayButton")
    state = app.ctl.wait_for(
        lambda s: s["detailVisible"] and s["detailItemId"] == item_id, 20,
        description="detail reopen")
    if state["detailFavorite"]:
        app.shot("phase-m2-detail-favorite.png")
    app.ctl.key("Right")
    time.sleep(0.2)
    app.ctl.key("Right")
    time.sleep(0.2)
    app.ctl.key("Return")
    app.ctl.wait_for(lambda s: s["detailFavorite"] == before, 15,
                     description="favorite restore")
    app.ctl.key("Escape")
    app.ctl.wait_for(lambda s: not s["detailVisible"], 20, description="detail back")
    state = app.ctl.wait_for(lambda s: s.get("favoritesCount") == initial_count, 20,
                             description="favorites restored")
    check("favorite toggle is restored", state.get("favoritesCount") == initial_count,
          (initial_count, state.get("favoritesCount")))


def mpris_section(app: RilfinApp) -> None:
    wait_home(app)
    check("MPRIS service is registered by default", mpris_available(app))
    check("MPRIS identity", mpris_get(app, "org.mpris.MediaPlayer2", "Identity") == 's "Rilfin"',
          mpris_get(app, "org.mpris.MediaPlayer2", "Identity"))
    check("MPRIS starts stopped",
          "Stopped" in mpris_get(app, "org.mpris.MediaPlayer2.Player", "PlaybackStatus"),
          mpris_get(app, "org.mpris.MediaPlayer2.Player", "PlaybackStatus"))

    app.ctl.click("rail-settings")
    app.ctl.wait_for(lambda s: s["screen"] == "settings", 10, description="settings")
    time.sleep(1)
    # The toggle sits below the fold now that Appearance is at the top of
    # Settings, so scroll until it is actually inside the window.
    for _ in range(20):
        rect = app.ctl.send("rect mediaControlsToggle")
        viewport = app.ctl.state().get("height", 1080)
        if (rect.get("ok") and rect.get("visible")
                and 120 <= rect.get("y", -1) <= viewport - 80):
            break
        app.ctl.send("wheel 0 -1 4")
        time.sleep(0.2)
    app.shot("phase-m2-settings-media-controls.png")
    app.ctl.click("mediaControlsToggle")
    app.ctl.wait_for(lambda s: not s["settings"]["showInMediaControls"], 10,
                     description="media controls off")
    deadline = time.time() + 5
    while mpris_available(app) and time.time() < deadline:
        time.sleep(0.2)
    check("MPRIS unregisters when disabled", not mpris_available(app))

    app.ctl.click("mediaControlsToggle")
    app.ctl.wait_for(lambda s: s["settings"]["showInMediaControls"], 10,
                     description="media controls on")
    deadline = time.time() + 5
    while not mpris_available(app) and time.time() < deadline:
        time.sleep(0.2)
    check("MPRIS registers again when enabled", mpris_available(app))

    app.ctl.click("rail-home")
    app.ctl.wait_for(lambda s: s["screen"] == "home", 10, description="home")
    open_hero_detail(app)
    time.sleep(1)
    app.ctl.key("Return")
    time.sleep(0.6)
    if app.ctl.state().get("detailResumeDialog"):
        app.ctl.key("Return")
    app.ctl.wait_for(
        lambda s: s["player"]["active"] and not s["player"]["loading"], 30,
        description="playback")
    app.ctl.wait_for(lambda s: s["player"]["position"] > 2, 20, description="position")

    deadline = time.time() + 10
    metadata = ""
    while time.time() < deadline:
        metadata = mpris_get(app, "org.mpris.MediaPlayer2.Player", "Metadata")
        if "xesam:title" in metadata and "mpris:artUrl" in metadata:
            break
        time.sleep(0.5)
    check("MPRIS playback status is Playing",
          "Playing" in mpris_get(app, "org.mpris.MediaPlayer2.Player", "PlaybackStatus"))
    check("MPRIS metadata has title and artwork",
          "xesam:title" in metadata and "mpris:artUrl" in metadata
          and "file://" in metadata, metadata[:200])
    art_path = ""
    if "file://" in metadata:
        start = metadata.index("file://")
        end = metadata.find('"', start)
        art_path = metadata[start + len("file://"):end]
    check("MPRIS artwork is in the local cache", bool(art_path) and os.path.exists(art_path),
          art_path)

    subprocess.run(
        ["busctl", "--user", "--no-pager", "call", mpris_service(app),
         "/org/mpris/MediaPlayer2", "org.mpris.MediaPlayer2.Player", "PlayPause"],
        capture_output=True, timeout=10)
    app.ctl.wait_for(lambda s: s["player"]["paused"], 10, description="MPRIS pause")
    check("MPRIS PlayPause pauses",
          "Paused" in mpris_get(app, "org.mpris.MediaPlayer2.Player", "PlaybackStatus"))
    subprocess.run(
        ["busctl", "--user", "--no-pager", "call", mpris_service(app),
         "/org/mpris/MediaPlayer2", "org.mpris.MediaPlayer2.Player", "PlayPause"],
        capture_output=True, timeout=10)
    app.ctl.wait_for(lambda s: not s["player"]["paused"], 10, description="MPRIS resume")

    app.ctl.key("Escape")
    app.ctl.wait_for(lambda s: not s["player"]["active"], 20, description="player closed")
    check("MPRIS remains registered after playback", mpris_available(app))


def scroll_section(app: RilfinApp) -> None:
    wait_home(app)
    refresh = app.ctl.send("frameStats 1")["refreshHz"]
    check("display refresh reported", refresh > 0, refresh)

    def measure_home_step() -> float:
        app.ctl.send("wheel 0 100 40")
        time.sleep(0.5)
        before = app.ctl.state().get("homeScroll", {})
        app.ctl.send("wheel 0 -1 1")
        time.sleep(0.3)
        after = app.ctl.state().get("homeScroll", {})
        return after.get("contentY", 0) - before.get("contentY", 0)

    home_step = measure_home_step()
    if home_step == 0:
        # A synthetic wheel can be dropped before the window has a pointer
        # position on an unfocused workspace; retry once.
        time.sleep(0.5)
        home_step = measure_home_step()
    check("home wheel step is 1.25 rows", 250 < home_step < 550, home_step)

    def home_scroll() -> dict:
        return app.ctl.state().get("homeScroll", {})

    def reset_home_top() -> None:
        app.ctl.send("wheel 0 100 40")
        time.sleep(0.5)

    reset_home_top()
    before = home_scroll()
    max_y = max(0.0, before.get("contentHeight", 0) - before.get("height", 0))
    expected_burst = min(max_y - before.get("contentY", 0), home_step * 3)
    app.ctl.send("wheel 0 -1 3")
    time.sleep(0.5)
    burst_delta = home_scroll().get("contentY", 0) - before.get("contentY", 0)
    check("home wheel burst keeps all queued notches",
          abs(burst_delta - expected_burst) < max(8.0, home_step * 0.1),
          (burst_delta, expected_burst, max_y))

    reset_home_top()
    before = home_scroll()
    app.ctl.send("wheelRaw 0 -120 0 -20 1 none")
    time.sleep(0.4)
    mixed_delta = home_scroll().get("contentY", 0) - before.get("contentY", 0)
    check("mouse wheel uses angle delta when pixel delta is also present",
          abs(mixed_delta - home_step) < max(8.0, home_step * 0.1),
          (mixed_delta, home_step))

    reset_home_top()
    before = home_scroll()
    app.ctl.send("wheelRaw 0 -60 0 0 2 none")
    time.sleep(0.4)
    fractional_delta = home_scroll().get("contentY", 0) - before.get("contentY", 0)
    check("fractional wheel deltas accumulate",
          abs(fractional_delta - home_step) < max(8.0, home_step * 0.1),
          (fractional_delta, home_step))

    reset_home_top()
    before = home_scroll()
    app.ctl.send("wheelRaw 0 -60 0 -80 1 update")
    time.sleep(0.4)
    touch_delta = home_scroll().get("contentY", 0) - before.get("contentY", 0)
    check("touchpad pixel scroll stays pixel-precise", abs(touch_delta - 80) < 2,
          touch_delta)

    reset_home_top()
    app.ctl.send("wheel 0 -1 1")
    time.sleep(0.5)
    app.shot("phase-m2-home-scroll.png")

    libraries = app.ctl.state()["libraries"]
    library = next((item for item in libraries if item["name"] == "Series"), None)
    if library is None and libraries:
        library = libraries[0]
    check("library for scroll present", library is not None)
    if library is not None:
        app.ctl.click("rail-" + library["id"])
        app.ctl.wait_for(
            lambda s: s["library"]["id"] == library["id"]
            and s["library"]["itemCount"] > 0, 30, description="library load")
        # A narrow tile creates enough rows to scroll even on small libraries.
        app.ctl.resize(960, 1056)
        time.sleep(2)
        def measure_grid_step() -> float:
            app.ctl.send("wheel 0 100 40")
            time.sleep(0.5)
            before = app.ctl.state().get("gridScroll", {})
            app.ctl.send("wheel 0 -1 1")
            time.sleep(0.3)
            after = app.ctl.state().get("gridScroll", {})
            return after.get("contentY", 0) - before.get("contentY", 0)

        grid_step = measure_grid_step()
        if grid_step == 0:
            time.sleep(0.5)
            grid_step = measure_grid_step()
        check("grid wheel step is half a poster row", 70 < grid_step < 250, grid_step)

        app.ctl.send("wheel 0 100 40")
        time.sleep(0.5)
        grid_before = app.ctl.state().get("gridScroll", {})
        grid_max = max(0.0, grid_before.get("contentHeight", 0)
                       - grid_before.get("height", 0))
        grid_expected = min(grid_max - grid_before.get("contentY", 0), grid_step * 3)
        app.ctl.send("wheel 0 -1 3")
        time.sleep(0.5)
        grid_after = app.ctl.state().get("gridScroll", {})
        grid_burst = grid_after.get("contentY", 0) - grid_before.get("contentY", 0)
        check("grid wheel burst keeps all queued notches",
              abs(grid_burst - grid_expected) < max(8.0, grid_step * 0.1),
              (grid_burst, grid_expected, grid_max))

        app.ctl.send("wheel 0 100 40")
        time.sleep(0.5)
        app.ctl.send("wheel 0 -1 1")
        time.sleep(0.5)
        app.shot("phase-m2-scroll.png")
        app.ctl.resize(1920, 1080)
        time.sleep(1)

    warnings = [line for line in app.log_text().splitlines()
                if ".qml" in line.lower()
                and ("warning" in line.lower() or "error" in line.lower())]
    check("scroll has no QML warnings", not warnings, warnings)


def search_section(app: RilfinApp) -> None:
    wait_home(app)
    app.ctl.click("rail-search")
    app.ctl.wait_for(lambda s: s["screen"] == "search", 10,
                     description="search screen")
    time.sleep(0.5)
    app.ctl.click("searchField")
    app.ctl.text("inter")
    state = app.ctl.wait_for(
        lambda s: s["search"]["query"] == "inter"
        and s["search"]["resultCount"] > 0, 20, description="search results")
    check("search results", state["search"]["resultCount"] > 0, state["search"])
    app.shot("phase6-search.png")

    app.ctl.key("Down")
    time.sleep(0.3)
    app.ctl.key("Return")
    state = app.ctl.wait_for(lambda s: s["detailVisible"], 20,
                             description="search detail")
    check("search opens detail", state["detailVisible"])
    app.ctl.key("Escape")
    app.ctl.wait_for(lambda s: not s["detailVisible"], 20,
                     description="search back")


def settings_section(app: RilfinApp) -> None:
    wait_home(app)
    app.ctl.click("rail-settings")
    app.ctl.wait_for(lambda s: s["screen"] == "settings", 10,
                     description="settings screen")
    time.sleep(1)
    app.shot("phase7-settings.png")
    app.ctl.resize(960, 1056)
    time.sleep(2)
    app.shot("phase7-settings-half.png")
    app.ctl.resize(1920, 1080)
    time.sleep(1)

    app.ctl.send("wheel 0 -1 15")
    time.sleep(0.5)

    app.ctl.click("preferredAudioField")
    app.ctl.key("Home")
    app.ctl.text("jpn")
    app.ctl.click("preferredSubtitleField")
    app.ctl.key("Home")
    app.ctl.text("eng")
    app.ctl.key("Return")
    state = app.ctl.wait_for(
        lambda s: s["settings"]["preferredAudioLanguage"] == "jpn"
        and s["settings"]["preferredSubtitleLanguage"] == "eng", 10,
        description="preferences persisted")
    check("preferred languages persisted",
          state["settings"]["preferredAudioLanguage"] == "jpn"
          and state["settings"]["preferredSubtitleLanguage"] == "eng",
          state["settings"])

    app.ctl.send("wheel 0 -1 40")
    time.sleep(0.6)
    app.ctl.click("cacheLimit128")
    state = app.ctl.wait_for(lambda s: s["settings"]["imageCacheLimitMb"] == 128,
                             10, description="cache limit")
    check("cache limit applied", state["settings"]["imageCacheLimitMb"] == 128,
          state["settings"])
    app.ctl.click("clearCacheButton")
    state = app.ctl.wait_for(lambda s: s["settings"]["imageCacheSizeMb"] < 0.01,
                             10, description="cache cleared")
    check("clear cache", state["settings"]["imageCacheSizeMb"] < 0.01,
          state["settings"])


def player_section(app: RilfinApp) -> None:
    wait_home(app, 10)
    app.shot("phase4-final-home.png")
    # Use the hero button so this section does not depend on the hidden
    # workspace keeping QML keyboard focus after login.
    app.ctl.click("heroPlayButton")
    app.ctl.wait_for(lambda s: s["detailVisible"] and s["detailPlayLabel"], 20,
                     description="detail")
    time.sleep(1)
    app.shot("phase4-final-detail.png")

    app.ctl.key("Return")
    time.sleep(0.6)
    if app.ctl.state().get("detailResumeDialog"):
        app.ctl.key("Return")
    state = app.ctl.wait_for(
        lambda s: s["player"]["active"] and not s["player"]["loading"], 30,
        description="playback")
    check("player active", state["player"]["active"])
    if state.get("exposed"):
        try:
            state = app.ctl.wait_for(
                lambda s: bool(s["player"]["hwdec"])
                and bool(s["player"]["videoCodec"]), 15,
                description="technical details")
        except RilfinControlError:
            pass
        check("hardware decode", bool(state["player"]["hwdec"]),
              state["player"]["hwdec"])
        check("video codec", bool(state["player"]["videoCodec"]),
              state["player"]["videoCodec"])
    else:
        check("audio stream starts without an exposed window",
              bool(state["player"]["audioCodec"]),
              state["player"]["audioCodec"])
    if state["player"].get("segmentCount", 0) == 0:
        check("no segments means no skip button",
              not state["player"].get("skipButtonVisible"), state["player"])
    if not state["player"].get("trickplayAvailable"):
        check("no trickplay metadata still starts playback", state["player"]["active"])
    check("single media source is reported",
          len(state["player"].get("sourceOptions", [])) == 1
          and state["player"].get("sourceIndex") == 0
          and bool(state["player"].get("sourceLabel")),
          (state["player"].get("sourceOptions"),
           state["player"].get("sourceIndex"),
           state["player"].get("sourceLabel")))
    source_button = item_rect(app, "sourceButton")
    check("single media source hides the version picker",
          bool(source_button and not source_button.get("visible")),
          source_button)
    audio_devices = state["player"].get("audioDevices", [])
    check("audio output devices are reported",
          len(audio_devices) > 0 and bool(state["player"].get("audioDeviceLabel")),
          (audio_devices, state["player"].get("audioDeviceLabel")))
    if len(audio_devices) > 1:
        device_button = item_rect(app, "audioDeviceButton")
        check("audio output picker is visible", bool(device_button
              and device_button.get("visible")), device_button)
        app.ctl.click("audioDeviceButton")
        state = app.ctl.wait_for(
            lambda s: s.get("playerMenuAudioDevice") is True, 10,
            description="audio output menu")
        check("audio output menu opens", state.get("playerMenuAudioDevice"))
        app.ctl.click("audioDeviceTrackItem0")
        app.ctl.wait_for(
            lambda s: s.get("playerMenuAudioDevice") is False, 10,
            description="audio output menu close")
    app.ctl.hover("playerOverlay")
    time.sleep(0.3)
    duration_rect = item_rect(app, "playerDurationLabel")
    end_time_rect = item_rect(app, "playerTimeLabel")
    seek_rect = item_rect(app, "seekBar")
    help_rect = item_rect(app, "helpButton")
    check("duration label is visible", bool(duration_rect and duration_rect.get("visible")),
          duration_rect)
    check("end time label is visible", bool(end_time_rect and end_time_rect.get("visible")),
          end_time_rect)
    if duration_rect and seek_rect:
        check("duration sits at the end of the seek bar",
              duration_rect["x"] >= seek_rect["x"] + seek_rect["width"] - 1,
              (duration_rect, seek_rect))
    if end_time_rect and help_rect:
        check("end time sits beside the shortcuts icon",
              end_time_rect["x"] >= help_rect["x"] + help_rect["width"] - 1,
              (end_time_rect, help_rect))
        check("end time is vertically aligned with the shortcuts icon",
              abs((end_time_rect["y"] + end_time_rect["height"] / 2)
                  - (help_rect["y"] + help_rect["height"] / 2)) < 2,
              (end_time_rect, help_rect))
        app.shot("m8-player-time-layout.png")
    app.ctl.wait_for(lambda s: s["player"]["position"] > 2, 20,
                     description="position")
    time.sleep(2)
    app.shot("phase4-final-playing.png")

    app.ctl.click("subtitleButton")
    state = app.ctl.wait_for(lambda s: s.get("playerMenuSubtitle") is True, 10,
                             description="subtitle menu")
    check("subtitle menu open", state.get("playerMenuSubtitle"))
    check("controls visible with menu", state.get("playerControlsVisible"))
    time.sleep(0.5)
    app.shot("phase4-final-subtitle-menu.png")
    app.ctl.key("Escape")
    state = app.ctl.wait_for(lambda s: s.get("playerMenuSubtitle") is False, 10,
                             description="subtitle menu close")
    check("menu escape keeps player", state["player"]["active"])

    app.ctl.click("audioButton")
    state = app.ctl.wait_for(lambda s: s.get("playerMenuAudio") is True, 10,
                             description="audio menu")
    check("audio menu open", state.get("playerMenuAudio"))
    time.sleep(0.5)
    app.shot("phase4-final-audio-menu.png")
    app.ctl.key("Escape")
    app.ctl.wait_for(lambda s: s.get("playerMenuAudio") is False, 10,
                     description="audio menu close")

    subtitle_tracks = app.ctl.state()["player"]["subtitleTracks"]
    if len(subtitle_tracks) > 0:
        before = app.ctl.state()["player"]["subtitleTrackIndex"]
        app.ctl.key("S")
        time.sleep(0.5)
        after = app.ctl.state()["player"]["subtitleTrackIndex"]
        check("S cycles subtitles", before != after, (before, after))

    audio_tracks = app.ctl.state()["player"]["audioTracks"]
    if len(audio_tracks) > 1:
        before = app.ctl.state()["player"]["audioTrackIndex"]
        app.ctl.key("A")
        time.sleep(0.5)
        after = app.ctl.state()["player"]["audioTrackIndex"]
        check("A cycles audio", before != after, (before, after))

    app.ctl.key("Space")
    state = app.ctl.wait_for(lambda s: s["player"]["paused"], 10,
                             description="paused")
    check("pause", state["player"]["paused"])
    app.ctl.key("Space")
    app.ctl.wait_for(lambda s: not s["player"]["paused"], 10,
                     description="resumed")

    app.ctl.key("Escape")
    state = app.ctl.wait_for(lambda s: not s["player"]["active"], 20,
                             description="player closed")
    check("player closed", not state["player"]["active"])
    check("player destroyed", not state["playerOverlayPresent"])
    time.sleep(10)
    app.shot("phase4-final-home-after-stop.png")

    warnings = [line for line in app.log_text().splitlines()
                if ".qml" in line.lower()
                and ("warning" in line.lower() or "error" in line.lower())]
    check("no QML warnings", not warnings, warnings)


def up_next_section(app: RilfinApp) -> None:
    wait_home(app, 10)
    episode = find_episode_with_neighbors(app)
    if episode is None:
        check("episode with neighbours available for up next", False)
        return
    middle_id, _previous_id, next_id = episode

    def start_middle() -> dict:
        app.ctl.send(f"play {middle_id}")
        return app.ctl.wait_for(
            lambda s: s["player"]["active"] and not s["player"]["loading"]
            and s["player"]["itemId"] == middle_id
            and s["player"]["duration"] > 0
            and s["player"]["hasNextEpisode"],
            30, description="episode with neighbours")

    state = start_middle()
    duration = state["player"]["duration"]
    check("up next episode has a duration", duration > 30, duration)
    app.ctl.seek(max(0.0, duration - 25.0))
    state = app.ctl.wait_for(
        lambda s: s["player"]["upNextVisible"], 30,
        description="up next prompt")
    remaining = state["player"]["duration"] - state["player"]["position"]
    check("up next prompt appears before the end",
          state["player"]["upNextVisible"], state["player"])
    check("up next prompt appears around 20 s before the end",
          5 <= remaining <= 21, (remaining, state["player"]["upNextSeconds"]))
    check("up next countdown is positive",
          state["player"]["upNextSeconds"] > 0, state["player"])
    rect = item_rect(app, "upNextCard")
    check("up next card is visible", bool(rect and rect.get("visible")), rect)
    app.shot("m8-up-next.png")

    app.ctl.hover("playerOverlay")
    time.sleep(0.3)
    app.ctl.click("playerPlayButton")
    state = app.ctl.wait_for(lambda s: s["player"]["paused"], 10,
                             description="paused with up next")
    before = state["player"]["upNextSeconds"]
    time.sleep(2)
    after = app.ctl.state()["player"]["upNextSeconds"]
    check("up next countdown pauses with playback", before == after,
          (before, after))
    app.ctl.click("playerPlayButton")
    app.ctl.wait_for(lambda s: not s["player"]["paused"], 10,
                     description="resumed with up next")

    app.ctl.click("upNextPlayButton")
    state = app.ctl.wait_for(
        lambda s: s["player"]["active"] and not s["player"]["loading"]
        and s["player"]["itemId"] == next_id,
        30, description="play now advances")
    check("play now starts the next episode",
          state["player"]["itemId"] == next_id,
          (next_id, state["player"]["itemId"]))

    close_player(app)
    state = start_middle()
    app.ctl.seek(max(0.0, state["player"]["duration"] - 25.0))
    app.ctl.wait_for(lambda s: s["player"]["upNextVisible"], 30,
                     description="up next prompt for dismiss")
    app.ctl.click("upNextDismissButton")
    state = app.ctl.wait_for(
        lambda s: not s["player"]["upNextVisible"], 10,
        description="up next dismissed")
    position_before = state["player"]["position"]
    check("dismiss hides the prompt", not state["player"]["upNextVisible"],
          state["player"])
    time.sleep(1.5)
    state = app.ctl.state()
    check("dismiss keeps playback running",
          state["player"]["active"]
          and state["player"]["position"] > position_before,
          (position_before, state["player"]["position"]))

    app.ctl.seek(max(0.0, state["player"]["duration"] - 1.0))
    state = app.ctl.wait_for(lambda s: not s["player"]["active"], 20,
                             description="dismissed playback ends")
    check("dismiss prevents autoplay", state["player"]["itemId"] != next_id,
          (next_id, state["player"]["itemId"]))

    movies = find_movie_ids(app, 2)
    if len(movies) < 2:
        print("SKIP queued movie up next: fewer than two movies on the server")
        return
    app.ctl.queue(movies[:2])
    state = app.ctl.wait_for(
        lambda s: s["player"]["active"] and not s["player"]["loading"]
        and s["player"]["itemId"] == movies[0]
        and s["player"]["duration"] > 0
        and s["player"]["queueActive"], 30, description="queued movie playback")
    app.ctl.seek(max(0.0, state["player"]["duration"] - 25.0))
    state = app.ctl.wait_for(lambda s: s["player"]["upNextVisible"], 30,
                             description="queued movie up next")
    check("up next prompt appears for queued movies",
          state["player"]["upNextVisible"], state["player"])
    app.ctl.click("upNextPlayButton")
    state = app.ctl.wait_for(
        lambda s: s["player"]["itemId"] == movies[1] and s["player"]["active"],
        30, description="queued movie advance")
    check("play now advances a queued movie",
          state["player"]["itemId"] == movies[1],
          (movies[1], state["player"]["itemId"]))
    close_player(app)

    warnings = [line for line in app.log_text().splitlines()
                if ".qml" in line.lower()
                and ("warning" in line.lower() or "error" in line.lower())]
    check("up next has no QML warnings", not warnings, warnings)


def queue_modes_section(app: RilfinApp) -> None:
    wait_home(app, 10)
    movies = find_movie_ids(app, 2)
    if len(movies) < 2:
        print("SKIP queue modes: fewer than two movies on the server")
        return
    app.ctl.queue(movies[:2])
    state = app.ctl.wait_for(
        lambda s: s["player"]["active"] and not s["player"]["loading"]
        and s["player"]["itemId"] == movies[0]
        and s["player"]["queueActive"] and s["player"]["duration"] > 0,
        30, description="queue mode playback")
    check("queue starts with repeat off and shuffle off",
          state["player"]["repeatMode"] == "off"
          and not state["player"]["shuffleEnabled"],
          (state["player"]["repeatMode"], state["player"]["shuffleEnabled"]))
    repeat_rect = item_rect(app, "repeatButton")
    shuffle_rect = item_rect(app, "shuffleButton")
    check("repeat and shuffle controls are visible",
          bool(repeat_rect and repeat_rect.get("visible")
               and shuffle_rect and shuffle_rect.get("visible")),
          (repeat_rect, shuffle_rect))

    app.ctl.click("repeatButton")
    state = app.ctl.wait_for(lambda s: s["player"]["repeatMode"] == "all", 10,
                             description="repeat all")
    check("repeat all is applied", state["player"]["repeatMode"] == "all"
          and "all" in state["player"]["repeatModeLabel"],
          (state["player"]["repeatMode"], state["player"]["repeatModeLabel"]))
    app.shot("m9-queue-modes.png")

    app.ctl.seek(max(0.0, state["player"]["duration"] - 1.0))
    state = app.ctl.wait_for(
        lambda s: s["player"]["active"] and not s["player"]["loading"]
        and s["player"]["itemId"] == movies[1] and s["player"]["duration"] > 0,
        30, description="repeat all first advance")
    check("repeat all advances to the next item",
          state["player"]["itemId"] == movies[1],
          (movies[1], state["player"]["itemId"]))
    app.ctl.seek(max(0.0, state["player"]["duration"] - 1.0))
    state = app.ctl.wait_for(
        lambda s: s["player"]["active"] and not s["player"]["loading"]
        and s["player"]["itemId"] == movies[0] and s["player"]["duration"] > 0,
        30, description="repeat all wrap")
    check("repeat all wraps to the first item",
          state["player"]["itemId"] == movies[0],
          (movies[0], state["player"]["itemId"]))

    app.ctl.click("repeatButton")
    state = app.ctl.wait_for(lambda s: s["player"]["repeatMode"] == "one", 10,
                             description="repeat one")
    check("repeat one is applied", state["player"]["repeatMode"] == "one",
          state["player"]["repeatMode"])
    app.ctl.seek(max(0.0, state["player"]["duration"] - 1.0))
    state = app.ctl.wait_for(
        lambda s: s["player"]["active"] and not s["player"]["loading"]
        and s["player"]["itemId"] == movies[0]
        and s["player"]["position"] < 10,
        30, description="repeat one restart")
    check("repeat one restarts the current item",
          state["player"]["itemId"] == movies[0]
          and state["player"]["position"] < 10,
          (state["player"]["itemId"], state["player"]["position"]))

    app.ctl.click("repeatButton")
    app.ctl.wait_for(lambda s: s["player"]["repeatMode"] == "off", 10,
                     description="repeat off")
    current_before = app.ctl.state()["player"]["itemId"]
    app.ctl.click("shuffleButton")
    state = app.ctl.wait_for(lambda s: s["player"]["shuffleEnabled"] is True, 10,
                             description="shuffle on")
    check("shuffle keeps the current item",
          state["player"]["itemId"] == current_before,
          (current_before, state["player"]["itemId"]))
    app.ctl.click("shuffleButton")
    app.ctl.wait_for(lambda s: s["player"]["shuffleEnabled"] is False, 10,
                     description="shuffle off")

    app.ctl.resize(960, 1056)
    time.sleep(1.5)
    repeat_rect = item_rect(app, "repeatButton")
    shuffle_rect = item_rect(app, "shuffleButton")
    check("compact layout hides repeat and shuffle",
          bool(repeat_rect and not repeat_rect.get("visible")
               and shuffle_rect and not shuffle_rect.get("visible")),
          (repeat_rect, shuffle_rect))
    app.ctl.resize(1920, 1080)
    time.sleep(0.8)
    close_player(app)

    warnings = [line for line in app.log_text().splitlines()
                if ".qml" in line.lower()
                and ("warning" in line.lower() or "error" in line.lower())]
    check("queue modes have no QML warnings", not warnings, warnings)


def remote_subtitles_section(app: RilfinApp) -> None:
    wait_home(app, 10)
    movies = find_movie_ids(app, 1)
    if not movies:
        check("movie available for remote subtitles", False)
        return
    app.ctl.send(f"play {movies[0]}")
    state = app.ctl.wait_for(
        lambda s: s["player"]["active"] and not s["player"]["loading"]
        and s["player"]["itemId"] == movies[0], 30,
        description="remote subtitle playback")
    app.ctl.hover("playerOverlay")
    time.sleep(0.3)
    app.ctl.click("subtitleButton")
    state = app.ctl.wait_for(lambda s: s.get("playerMenuSubtitle") is True, 10,
                             description="subtitle menu")
    tracks = state["player"].get("subtitleTracks") or []
    for _ in range(len(tracks) + 4):
        app.ctl.key("Down")
    app.ctl.key("Return")
    state = app.ctl.wait_for(
        lambda s: s.get("playerMenuRemoteSubtitle") is True, 10,
        description="remote subtitle menu")
    check("remote subtitle search opens", state.get("playerMenuRemoteSubtitle"))
    state = app.ctl.wait_for(
        lambda s: not s["player"]["remoteSubtitlesLoading"], 30,
        description="remote subtitle search result")
    error = state["player"].get("remoteSubtitlesError") or ""
    results = state["player"].get("remoteSubtitles") or []
    check("remote subtitle search reports a result or a server error",
          bool(error) or len(results) > 0, state["player"])
    if error:
        check("remote subtitle error is readable", len(error) > 10, error)
    if results:
        check("remote subtitle results carry ids and labels",
              all(r.get("id") and r.get("label") for r in results),
              results[:2])
        check("remote subtitle results expose their language",
              all("language" in r and "languageLabel" in r for r in results),
              results[:2])
        check("remote subtitle language is included in the label",
              all(not r.get("languageLabel")
                  or r["languageLabel"] in r["label"] for r in results),
              results[:2])
    app.ctl.key("Escape")
    app.ctl.wait_for(lambda s: not s.get("playerMenuRemoteSubtitle"), 10,
                     description="remote subtitle menu close")
    close_player(app)

    warnings = [line for line in app.log_text().splitlines()
                if ".qml" in line.lower()
                and ("warning" in line.lower() or "error" in line.lower())]
    check("remote subtitles have no QML warnings", not warnings, warnings)


def subtitle_autoselect_section(app: RilfinApp) -> None:
    found = find_episode_with_external_english(app)
    if not found:
        check("episode with external English subtitles available", False)
        return
    episode_id, episode_name = found

    wait_home(app, 10)
    app.ctl.click("rail-settings")
    app.ctl.wait_for(lambda s: s["screen"] == "settings", 10,
                     description="settings for subtitle auto-select")
    time.sleep(0.6)
    app.ctl.send("wheel 0 -1 15")
    time.sleep(0.5)
    app.ctl.click("preferredSubtitleField")
    app.ctl.key("Home")
    app.ctl.text("eng")
    app.ctl.key("Return")
    state = app.ctl.wait_for(
        lambda s: s["settings"]["preferredSubtitleLanguage"] == "eng", 10,
        description="subtitle language preference")
    check("preferred subtitle language saves as eng",
          state["settings"]["preferredSubtitleLanguage"] == "eng",
          state["settings"]["preferredSubtitleLanguage"])

    app.ctl.click("rail-home")
    app.ctl.wait_for(lambda s: s["screen"] == "home", 10, description="home")
    app.ctl.send(f"play {episode_id}")
    state = app.ctl.wait_for(
        lambda s: (s["player"]["active"] and not s["player"]["loading"]
                   and s["player"]["itemId"] == episode_id
                   and s["player"]["subtitleTrackIndex"] >= 0), 30,
        description=f"auto-selected subtitle for {episode_name}")
    index = state["player"]["subtitleTrackIndex"]
    tracks = state["player"]["subtitleTracks"] or []
    track = tracks[index] if 0 <= index < len(tracks) else {}
    language = (track.get("language") or "").lower()
    check("preferred English auto-selects a subtitle track",
          index >= 0 and language.startswith("en"),
          (episode_name, index, track))
    close_player(app)

    warnings = [line for line in app.log_text().splitlines()
                if ".qml" in line.lower()
                and ("warning" in line.lower() or "error" in line.lower())]
    check("subtitle auto-select has no QML warnings", not warnings, warnings)


def skip_segments_section(app: RilfinApp) -> None:
    wait_home(app, 10)
    app.ctl.click("rail-settings")
    app.ctl.wait_for(lambda s: s["screen"] == "settings", 10, description="settings")
    time.sleep(0.5)
    app.ctl.send("wheel 0 -1 12")
    time.sleep(0.6)
    app.ctl.click("autoSkipSegmentsToggle")
    state = app.ctl.wait_for(
        lambda s: s["settings"]["autoSkipSegments"] is True, 10,
        description="auto-skip enabled")
    check("auto-skip setting enables", state["settings"]["autoSkipSegments"])
    config_file = app.root / "config/rilfin/config.json"
    persisted = json.loads(config_file.read_text()) if config_file.exists() else {}
    check("auto-skip setting persists", persisted.get("autoSkipSegments") is True,
          persisted.get("autoSkipSegments"))
    app.shot("m8-settings-auto-skip.png")

    movies = find_movie_ids(app, 1)
    if not movies:
        check("movie available for auto-skip", False)
        return
    movie_id = movies[0]

    def start_movie() -> dict:
        app.ctl.send(f"play {movie_id}")
        return app.ctl.wait_for(
            lambda s: s["player"]["active"] and not s["player"]["loading"]
            and s["player"]["itemId"] == movie_id
            and s["player"]["duration"] > 0,
            30, description="movie playback")

    app.ctl.click("rail-home")
    app.ctl.wait_for(lambda s: s["screen"] == "home", 10, description="home")
    state = start_movie()
    position = state["player"]["position"]
    end = position + 6.0
    app.ctl.segments([{
        "Type": "Intro",
        "StartTicks": int(max(0.0, position - 1.0) * 10_000_000),
        "EndTicks": int(end * 10_000_000),
    }])
    state = app.ctl.wait_for(
        lambda s: s["player"]["position"] >= end - 0.5, 10,
        description="auto-skip intro")
    check("auto-skip seeks past the intro",
          state["player"]["position"] >= end - 0.5,
          (position, end, state["player"]["position"]))
    check("auto-skipped segment hides the manual button",
          not state["player"]["skipButtonVisible"], state["player"])
    app.ctl.segments([])
    close_player(app)

    app.ctl.click("rail-settings")
    app.ctl.wait_for(lambda s: s["screen"] == "settings", 10, description="settings")
    time.sleep(0.5)
    app.ctl.send("wheel 0 -1 12")
    time.sleep(0.6)
    app.ctl.click("autoSkipSegmentsToggle")
    app.ctl.wait_for(lambda s: s["settings"]["autoSkipSegments"] is False, 10,
                     description="auto-skip disabled")
    app.ctl.click("rail-home")
    app.ctl.wait_for(lambda s: s["screen"] == "home", 10, description="home")

    state = start_movie()
    position = state["player"]["position"]
    end = position + 8.0
    app.ctl.segments([{
        "Type": "Intro",
        "StartTicks": int(max(0.0, position - 1.0) * 10_000_000),
        "EndTicks": int(end * 10_000_000),
    }])
    time.sleep(2)
    state = app.ctl.state()
    check("manual skip button appears when auto-skip is off",
          state["player"]["skipButtonVisible"], state["player"])
    check("playback does not jump with auto-skip off",
          state["player"]["position"] < end,
          (position, end, state["player"]["position"]))
    app.ctl.click("skipSegmentButton")
    state = app.ctl.wait_for(
        lambda s: s["player"]["position"] >= end - 0.5, 10,
        description="manual skip")
    check("manual skip button seeks to the segment end",
          state["player"]["position"] >= end - 0.5,
          (end, state["player"]["position"]))
    app.ctl.segments([])
    close_player(app)

    warnings = [line for line in app.log_text().splitlines()
                if ".qml" in line.lower()
                and ("warning" in line.lower() or "error" in line.lower())]
    check("auto-skip has no QML warnings", not warnings, warnings)


def playback_parity_section(app: RilfinApp) -> None:
    wait_home(app, 10)

    app.ctl.click("rail-settings")
    app.ctl.wait_for(lambda s: s["screen"] == "settings", 10, description="settings")
    time.sleep(0.5)
    app.ctl.send("wheel 0 -1 12")
    time.sleep(0.6)

    app.ctl.click("quality-480p-3")
    state = app.ctl.wait_for(
        lambda s: s["settings"]["playbackQuality"] == "480p-3", 10,
        description="quality setting")
    check("quality setting changes", state["settings"]["playbackQuality"] == "480p-3",
          state["settings"])

    app.ctl.click("directPlayOnlyToggle")
    state = app.ctl.wait_for(
        lambda s: s["settings"]["directPlayOnly"] is True, 10,
        description="direct play only on")
    check("direct play only setting changes", state["settings"]["directPlayOnly"])
    app.ctl.click("directPlayOnlyToggle")
    app.ctl.wait_for(
        lambda s: s["settings"]["directPlayOnly"] is False, 10,
        description="direct play only off")

    app.ctl.click("hdrToneMapping-bt.2390")
    state = app.ctl.wait_for(
        lambda s: s["settings"]["hdrToneMapping"] == "bt.2390", 10,
        description="hdr tone mapping setting")
    check("hdr tone mapping setting changes",
          state["settings"]["hdrToneMapping"] == "bt.2390", state["settings"])

    app.ctl.click("audioPassthroughToggle")
    state = app.ctl.wait_for(
        lambda s: s["settings"]["audioPassthrough"] is True, 10,
        description="audio passthrough on")
    check("audio passthrough setting changes", state["settings"]["audioPassthrough"])
    app.ctl.click("audioPassthroughToggle")
    app.ctl.wait_for(
        lambda s: s["settings"]["audioPassthrough"] is False, 10,
        description="audio passthrough off")

    app.ctl.click("audioExclusiveToggle")
    state = app.ctl.wait_for(
        lambda s: s["settings"]["audioExclusive"] is True, 10,
        description="exclusive audio on")
    check("exclusive audio setting changes", state["settings"]["audioExclusive"])
    app.ctl.click("audioExclusiveToggle")
    app.ctl.wait_for(
        lambda s: s["settings"]["audioExclusive"] is False, 10,
        description="exclusive audio off")

    app.ctl.click("subtitleSize-large")
    app.ctl.click("subtitleBackground-solid")
    app.ctl.click("subtitlePosition-raised")
    state = app.ctl.wait_for(
        lambda s: s["settings"]["subtitleSize"] == "large"
        and s["settings"]["subtitleBackground"] == "solid"
        and s["settings"]["subtitlePosition"] == "raised", 10,
        description="subtitle style settings")
    check("subtitle style settings change",
          state["settings"]["subtitleSize"] == "large"
          and state["settings"]["subtitleBackground"] == "solid"
          and state["settings"]["subtitlePosition"] == "raised",
          state["settings"])

    app.ctl.click("timeDisplay-remaining")
    state = app.ctl.wait_for(
        lambda s: s["settings"]["timeDisplay"] == "remaining", 10,
        description="time display setting")
    check("time display setting changes", state["settings"]["timeDisplay"] == "remaining",
          state["settings"])
    app.ctl.click("timeDisplay-endsAt")
    app.ctl.wait_for(lambda s: s["settings"]["timeDisplay"] == "endsAt", 10,
                     description="time display default")

    config_file = app.root / "config/rilfin/config.json"
    persisted = json.loads(config_file.read_text()) if config_file.exists() else {}
    check("quality setting persists", persisted.get("playbackQuality") == "480p-3",
          persisted.get("playbackQuality"))
    check("hdr tone mapping persists", persisted.get("hdrToneMapping") == "bt.2390",
          persisted.get("hdrToneMapping"))
    check("subtitle style persists",
          persisted.get("subtitleSize") == "large"
          and persisted.get("subtitleBackground") == "solid"
          and persisted.get("subtitlePosition") == "raised",
          (persisted.get("subtitleSize"), persisted.get("subtitleBackground"),
           persisted.get("subtitlePosition")))
    check("time display persists", persisted.get("timeDisplay") == "endsAt",
          persisted.get("timeDisplay"))
    app.shot("m5-playback-settings.png")

    app.ctl.click("rail-home")
    app.ctl.wait_for(lambda s: s["screen"] == "home", 10, description="home")
    open_hero_detail(app)
    time.sleep(1)
    app.ctl.key("Return")
    time.sleep(0.6)
    if app.ctl.state().get("detailResumeDialog"):
        app.ctl.key("Return")
    state = app.ctl.wait_for(
        lambda s: s["player"]["active"] and not s["player"]["loading"], 30,
        description="transcoded playback")
    player = state["player"]
    check("quality limit starts a transcode", player["playMethod"] == "Transcode",
          (player["playMethod"], player["sourceBitrate"], player["playbackQuality"]))
    check("transcode badge", player["badge"] == "TRANSCODE", player["badge"])
    app.ctl.wait_for(lambda s: s["player"]["position"] > 2, 25,
                     description="transcoded position")
    state = app.ctl.wait_for(
        lambda s: len(s["player"].get("bufferedRanges") or []) > 0, 15,
        description="buffered ranges")
    check("seek bar receives buffered ranges", len(state["player"]["bufferedRanges"]) > 0,
          state["player"]["bufferedRanges"])
    app.shot("m56-player-buffered.png")

    app.ctl.click("qualityButton")
    state = app.ctl.wait_for(lambda s: s.get("playerMenuQuality") is True, 10,
                             description="quality menu")
    check("quality menu open", state.get("playerMenuQuality"))
    app.shot("m5-player-quality-menu.png")
    app.ctl.click("qualityTrackItem0")
    state = app.ctl.wait_for(
        lambda s: s["player"]["playbackQuality"] == "auto"
        and s["player"]["active"] and not s["player"]["loading"], 30,
        description="auto quality restart")
    check("quality menu switches back to direct play",
          state["player"]["playMethod"] == "DirectPlay",
          (state["player"]["playMethod"], state["player"]["playbackQuality"]))
    app.ctl.wait_for(lambda s: s["player"]["position"] > 2, 20,
                     description="direct playback position")
    time.sleep(2)

    state = app.ctl.state()["player"]
    check("ends-at time is shown by default", state["timeDisplay"] == "endsAt"
          and state["endTimeLabel"].startswith("Ends at "),
          (state["timeDisplay"], state["endTimeLabel"]))
    app.shot("m56-player-time-ends-at.png")
    app.ctl.click("playerTimeLabel")
    state = app.ctl.wait_for(lambda s: s["player"]["timeDisplay"] == "remaining", 10,
                             description="remaining time")
    check("time label switches to remaining", state["player"]["timeDisplay"] == "remaining",
          state["player"]["timeDisplay"])
    app.shot("m56-player-time-remaining.png")
    app.ctl.click("playerTimeLabel")
    state = app.ctl.wait_for(lambda s: s["player"]["timeDisplay"] == "total", 10,
                             description="total time")
    check("time label switches to duration", state["player"]["timeDisplay"] == "total",
          state["player"]["timeDisplay"])
    app.ctl.click("playerTimeLabel")
    app.ctl.wait_for(lambda s: s["player"]["timeDisplay"] == "endsAt", 10,
                     description="ends-at time")

    check_menu_alignment(app, "quality", "qualityButton", "qualityMenu")
    check_menu_alignment(app, "speed", "speedButton", "speedMenu")
    check_menu_alignment(app, "aspect", "aspectButton", "aspectMenu")
    check_menu_alignment(app, "audio", "audioButton", "audioMenu")
    check_menu_alignment(app, "subtitle", "subtitleButton", "subtitleMenu")

    baseline_before = app.ctl.state()["player"]["position"]
    time.sleep(2)
    baseline_delta = app.ctl.state()["player"]["position"] - baseline_before

    app.ctl.click("speedButton")
    state = app.ctl.wait_for(lambda s: s.get("playerMenuSpeed") is True, 10,
                             description="speed menu")
    check("speed menu open", state.get("playerMenuSpeed"))
    app.shot("m5-player-speed-menu.png")
    app.ctl.click("speedTrackItem4")
    state = app.ctl.wait_for(
        lambda s: abs(s["player"]["playbackSpeed"] - 1.5) < 0.001, 10,
        description="speed 1.5x")
    check("speed menu sets 1.5x", abs(state["player"]["playbackSpeed"] - 1.5) < 0.001,
          state["player"]["playbackSpeed"])
    before = app.ctl.state()["player"]["position"]
    time.sleep(2)
    after = app.ctl.state()["player"]["position"]
    fast_delta = after - before
    check("1.5x advances the clock faster than 1x",
          fast_delta > baseline_delta * 1.2 and fast_delta > 1.5,
          (baseline_delta, fast_delta))
    app.ctl.click("speedButton")
    app.ctl.wait_for(lambda s: s.get("playerMenuSpeed") is True, 10,
                     description="speed menu reopen")
    app.ctl.click("speedTrackItem2")
    state = app.ctl.wait_for(
        lambda s: abs(s["player"]["playbackSpeed"] - 1.0) < 0.001, 10,
        description="speed 1x")
    check("speed menu resets to 1x", abs(state["player"]["playbackSpeed"] - 1.0) < 0.001,
          state["player"]["playbackSpeed"])

    app.ctl.click("aspectButton")
    state = app.ctl.wait_for(lambda s: s.get("playerMenuAspect") is True, 10,
                             description="aspect menu")
    check("aspect menu open", state.get("playerMenuAspect"))
    app.shot("m5-player-aspect-menu.png")
    app.ctl.click("aspectTrackItem2")
    state = app.ctl.wait_for(lambda s: s["player"]["aspectMode"] == "4:3", 10,
                             description="aspect 4:3")
    check("aspect menu sets 4:3", state["player"]["aspectMode"] == "4:3",
          state["player"]["aspectMode"])
    app.ctl.click("aspectButton")
    app.ctl.wait_for(lambda s: s.get("playerMenuAspect") is True, 10,
                     description="aspect menu reopen")
    app.ctl.click("aspectTrackItem0")
    state = app.ctl.wait_for(lambda s: s["player"]["aspectMode"] == "auto", 10,
                             description="aspect auto")
    check("aspect menu resets to auto", state["player"]["aspectMode"] == "auto",
          state["player"]["aspectMode"])

    app.ctl.key("Plus")
    app.ctl.key("Plus")
    state = app.ctl.wait_for(lambda s: s["player"]["videoZoom"] > 0.05, 10,
                             description="zoom in")
    check("zoom keys zoom in", state["player"]["videoZoom"] > 0.05,
          state["player"]["videoZoom"])
    app.ctl.key("0")
    state = app.ctl.wait_for(lambda s: abs(s["player"]["videoZoom"]) < 0.001, 10,
                             description="zoom reset")
    check("0 resets zoom", abs(state["player"]["videoZoom"]) < 0.001,
          state["player"]["videoZoom"])

    app.ctl.key("Z")
    app.ctl.key("Z")
    state = app.ctl.wait_for(lambda s: abs(s["player"]["subtitleDelay"] + 0.2) < 0.001,
                             10, description="subtitle delay")
    check("Z decreases subtitle delay", abs(state["player"]["subtitleDelay"] + 0.2) < 0.001,
          state["player"]["subtitleDelay"])
    app.shot("m5-player-subtitle-delay.png")
    app.ctl.key("X")
    state = app.ctl.wait_for(lambda s: abs(s["player"]["subtitleDelay"] + 0.1) < 0.001,
                             10, description="subtitle delay up")
    check("X increases subtitle delay", abs(state["player"]["subtitleDelay"] + 0.1) < 0.001,
          state["player"]["subtitleDelay"])
    app.ctl.key("Shift+Z")
    state = app.ctl.wait_for(lambda s: abs(s["player"]["subtitleDelay"]) < 0.001,
                             10, description="subtitle delay reset")
    check("Shift+Z resets subtitle delay", abs(state["player"]["subtitleDelay"]) < 0.001,
          state["player"]["subtitleDelay"])

    app.ctl.click("subtitleButton")
    state = app.ctl.wait_for(lambda s: s.get("playerMenuSubtitle") is True, 10,
                             description="subtitle menu for sync")
    tracks = state["player"].get("subtitleTracks") or []
    for _ in range(len(tracks) + 4):
        app.ctl.key("Down")
    app.ctl.key("Up")
    app.ctl.key("Return")
    state = app.ctl.wait_for(lambda s: s.get("playerMenuSubtitleSync") is True, 10,
                             description="subtitle sync menu")
    check("subtitle sync menu opens", state.get("playerMenuSubtitleSync"))

    for _ in range(3):
        app.ctl.key("Down")
    app.ctl.key("Return")
    state = app.ctl.wait_for(lambda s: abs(s["player"]["subtitleDelay"] - 10.0) < 0.01,
                             10, description="sync offset later")
    check("sync menu offsets subtitles later",
          abs(state["player"]["subtitleDelay"] - 10.0) < 0.01,
          state["player"]["subtitleDelay"])
    check("sync offset reaches mpv",
          abs(state["player"].get("mpvSubtitleDelay", 0) - 10.0) < 0.01,
          state["player"].get("mpvSubtitleDelay"))
    check("sync offset label is signed",
          state["player"]["subtitleDelayLabel"] == "+10.0 s",
          state["player"]["subtitleDelayLabel"])
    pill = item_rect(app, "subtitleDelayPill")
    check("subtitle delay pill is visible", bool(pill and pill.get("visible")), pill)

    for _ in range(3):
        app.ctl.key("Up")
    app.ctl.key("Return")
    app.ctl.wait_for(lambda s: abs(s["player"]["subtitleDelay"]) < 0.01, 10,
                     description="sync offset reset")

    for _ in range(3):
        app.ctl.key("Up")
    app.ctl.key("Return")
    state = app.ctl.wait_for(lambda s: abs(s["player"]["subtitleDelay"] + 10.0) < 0.01,
                             10, description="sync offset earlier")
    check("sync menu offsets subtitles earlier",
          abs(state["player"]["subtitleDelay"] + 10.0) < 0.01,
          state["player"]["subtitleDelay"])

    for _ in range(3):
        app.ctl.key("Down")
    app.ctl.key("Return")
    app.ctl.wait_for(lambda s: abs(s["player"]["subtitleDelay"]) < 0.01, 10,
                     description="sync offset reset again")

    for _ in range(6):
        app.ctl.key("Down")
    app.ctl.key("Return")
    state = app.ctl.wait_for(
        lambda s: abs(s["player"]["subtitleSpeed"] - 1.01) < 0.0001, 10,
        description="subtitle drift speed")
    check("sync menu adjusts drift speed",
          abs(state["player"]["subtitleSpeed"] - 1.01) < 0.0001,
          state["player"]["subtitleSpeed"])
    check("drift speed reaches mpv",
          abs(state["player"].get("mpvSubtitleSpeed", 0) - 1.01) < 0.0001,
          state["player"].get("mpvSubtitleSpeed"))

    app.ctl.key("Up")
    app.ctl.key("Return")
    state = app.ctl.wait_for(
        lambda s: abs(s["player"]["subtitleSpeed"] - 1.0) < 0.0001, 10,
        description="drift speed reset")
    check("sync menu resets drift speed",
          abs(state["player"]["subtitleSpeed"] - 1.0) < 0.0001,
          state["player"]["subtitleSpeed"])

    for _ in range(5):
        app.ctl.key("Up")
    app.ctl.key("Return")
    app.ctl.wait_for(lambda s: abs(s["player"]["subtitleDelay"]) < 0.01, 10,
                     description="sync offset final reset")
    app.ctl.key("Escape")
    app.ctl.wait_for(lambda s: not s.get("playerMenuSubtitleSync"), 10,
                     description="sync menu close")

    check("subtitle style is applied in the player",
          "Large" in state["player"]["subtitleStyleLabel"]
          and "Solid" in state["player"]["subtitleStyleLabel"]
          and "Raised" in state["player"]["subtitleStyleLabel"],
          state["player"]["subtitleStyleLabel"])

    app.ctl.resize(960, 1056)
    time.sleep(1.5)
    state = app.ctl.state()
    check("player controls fit a narrow tile", state["player"]["active"]
          and state["width"] <= 1000, (state["width"], state["player"]["active"]))
    help_rect = item_rect(app, "helpButton")
    check("narrow player controls stay inside the window",
          help_rect is not None
          and help_rect["x"] + help_rect["width"] <= state["width"],
          help_rect)
    duration_rect = item_rect(app, "playerDurationLabel")
    end_time_rect = item_rect(app, "playerTimeLabel")
    check("narrow duration stays inside the window",
          bool(duration_rect and duration_rect.get("visible")
               and duration_rect["x"] + duration_rect["width"] <= state["width"]),
          (duration_rect, state["width"]))
    check("narrow layout hides the inline end time to avoid overflow",
          bool(end_time_rect and not end_time_rect.get("visible")),
          end_time_rect)
    check_menu_alignment(app, "narrow quality", "qualityButton", "qualityMenu")
    check_menu_alignment(app, "narrow speed", "speedButton", "speedMenu")
    app.ctl.click("speedButton")
    time.sleep(0.3)
    app.shot("m56-player-menu-960.png")
    app.ctl.key("Escape")
    app.shot("m5-player-960.png")
    app.ctl.resize(1920, 1080)
    time.sleep(1.5)

    app.ctl.key("i")
    app.ctl.wait_for(lambda s: s.get("playerStatsVisible") is True, 10,
                     description="stats card")
    time.sleep(0.5)
    app.shot("m5-player-stats.png")
    app.ctl.key("Escape")
    app.ctl.wait_for(lambda s: s.get("playerStatsVisible") is False, 10,
                     description="stats close")
    app.ctl.key("Escape")
    app.ctl.wait_for(lambda s: not s["player"]["active"], 20,
                     description="player closed")

    persisted = json.loads(config_file.read_text()) if config_file.exists() else {}
    check("quality menu persists the choice", persisted.get("playbackQuality") == "auto",
          persisted.get("playbackQuality"))

    hdr = find_hdr_item(app)
    if hdr is None:
        check("HDR item available for verification", False)
    else:
        hdr_id, hdr_type = hdr
        app.ctl.send(f"play {hdr_id}")
        state = app.ctl.wait_for(
            lambda s: s["player"]["active"] and not s["player"]["loading"]
            and s["player"]["hdrActive"], 30, description="HDR playback")
        check("HDR item reports its range", state["player"]["hdrActive"]
              and state["player"]["videoRangeType"] == hdr_type,
              (hdr_type, state["player"]["videoRangeType"]))
        check("HDR tone mapping is applied",
              state["player"]["hdrToneMapping"] == "bt.2390",
              state["player"]["hdrToneMapping"])
        check("speed resets per item", abs(state["player"]["playbackSpeed"] - 1.0) < 0.001,
              state["player"]["playbackSpeed"])
        check("aspect resets per item", state["player"]["aspectMode"] == "auto",
              state["player"]["aspectMode"])
        check("zoom resets per item", abs(state["player"]["videoZoom"]) < 0.001,
              state["player"]["videoZoom"])
        app.ctl.key("i")
        app.ctl.wait_for(lambda s: s.get("playerStatsVisible") is True, 10,
                         description="HDR stats card")
        time.sleep(0.5)
        app.shot("m5-player-stats-hdr.png")
        app.ctl.key("Escape")
        app.ctl.wait_for(lambda s: s.get("playerStatsVisible") is False, 10,
                         description="HDR stats close")
        app.ctl.key("Escape")
        app.ctl.wait_for(lambda s: not s["player"]["active"], 20,
                         description="HDR player closed")

    chapter = find_chapter_item(app, 3)
    if chapter is None:
        check("chaptered item available for verification", False)
    else:
        chapter_id, chapter_count = chapter
        app.ctl.send(f"play {chapter_id}")
        state = app.ctl.wait_for(
            lambda s: s["player"]["active"] and not s["player"]["loading"]
            and len(s["player"]["chapters"]) >= 3, 30, description="chapter playback")
        chapters = state["player"]["chapters"]
        check("chapter metadata is loaded", len(chapters) == chapter_count,
              (chapter_count, len(chapters)))
        app.ctl.click("chaptersButton")
        state = app.ctl.wait_for(lambda s: s.get("playerMenuChapter") is True, 10,
                                 description="chapter menu")
        check("chapter menu open", state.get("playerMenuChapter"))
        chapter_rect = item_rect(app, "chapterMenu")
        chapter_button_rect = item_rect(app, "chaptersButton")
        if chapter_rect and chapter_button_rect:
            check("chapter menu aligns with its button",
                  abs((chapter_rect["x"] + chapter_rect["width"] / 2)
                      - (chapter_button_rect["x"] + chapter_button_rect["width"] / 2)) < 48,
                  (chapter_rect, chapter_button_rect))
        app.shot("m5-player-chapters.png")
        target = chapters[1]["startSeconds"]
        app.ctl.click("chapterTrackItem1")
        state = app.ctl.wait_for(
            lambda s: s["player"]["currentChapter"] == 1
            and abs(s["player"]["position"] - target) < 3, 15,
            description="chapter seek")
        check("chapter menu seeks to a chapter",
              state["player"]["currentChapter"] == 1
              and abs(state["player"]["position"] - target) < 3,
              (target, state["player"]["position"], state["player"]["currentChapter"]))
        next_start = chapters[2]["startSeconds"]
        app.ctl.key("Period")
        state = app.ctl.wait_for(
            lambda s: s["player"]["currentChapter"] == 2
            and abs(s["player"]["position"] - next_start) < 3, 15,
            description="next chapter")
        check("next chapter key seeks forward",
              state["player"]["currentChapter"] == 2
              and abs(state["player"]["position"] - next_start) < 3,
              (next_start, state["player"]["position"], state["player"]["currentChapter"]))
        app.ctl.resize(960, 1056)
        time.sleep(1.5)
        check("chapter controls fit a narrow tile", app.ctl.state()["player"]["active"])
        app.shot("m5-player-chapters-960.png")
        app.ctl.resize(1920, 1080)
        time.sleep(1.5)
        app.ctl.key("Escape")
        app.ctl.wait_for(lambda s: not s["player"]["active"], 20,
                         description="chapter player closed")

    episode = find_episode_with_neighbors(app)
    if episode is None:
        check("episode with neighbours available", False)
    else:
        middle_id, previous_id, next_id = episode
        app.ctl.send(f"play {middle_id}")
        state = app.ctl.wait_for(
            lambda s: s["player"]["active"] and not s["player"]["loading"]
            and s["player"]["itemId"] == middle_id
            and s["player"]["hasPreviousEpisode"] and s["player"]["hasNextEpisode"],
            30, description="episode neighbours")
        check("episode neighbours are available",
              state["player"]["hasPreviousEpisode"] and state["player"]["hasNextEpisode"],
              (state["player"]["hasPreviousEpisode"], state["player"]["hasNextEpisode"]))
        time.sleep(0.5)
        previous_rect = item_rect(app, "previousEpisodeButton")
        next_rect = item_rect(app, "nextEpisodeButton")
        check("episode buttons are visible",
              bool(previous_rect and previous_rect.get("visible"))
              and bool(next_rect and next_rect.get("visible")),
              (previous_rect, next_rect))
        check("episode buttons are laid out separately",
              bool(previous_rect and next_rect)
              and previous_rect["x"] < next_rect["x"],
              (previous_rect, next_rect))
        app.ctl.click("previousEpisodeButton")
        state = app.ctl.wait_for(
            lambda s: s["player"]["itemId"] == previous_id
            and s["player"]["active"] and not s["player"]["loading"]
            and s["player"]["hasNextEpisode"],
            30, description="previous episode")
        check("previous episode button changes the item",
              state["player"]["itemId"] == previous_id,
              (previous_id, state["player"]["itemId"]))
        app.ctl.click("nextEpisodeButton")
        state = app.ctl.wait_for(
            lambda s: s["player"]["itemId"] == middle_id,
            30, description="next episode")
        check("next episode button changes the item",
              state["player"]["itemId"] == middle_id,
              (middle_id, state["player"]["itemId"]))

        app.ctl.key("P")
        state = app.ctl.wait_for(
            lambda s: s.get("miniPlayer") is True and s["width"] <= 600, 10,
            description="mini player")
        check("mini player shrinks the window", state["width"] <= 600
              and state["player"]["active"], (state["width"], state["player"]["active"]))
        time.sleep(0.5)
        app.shot("m56-player-mini.png")
        app.ctl.key("P")
        state = app.ctl.wait_for(
            lambda s: s.get("miniPlayer") is False and s["width"] > 1000, 10,
            description="mini player restore")
        check("mini player restores the window", state["width"] > 1000
              and state["player"]["active"], (state["width"], state["player"]["active"]))
        app.ctl.key("Escape")
        app.ctl.wait_for(lambda s: not s["player"]["active"], 20,
                         description="episode player closed")

    app.ctl.click("rail-settings")
    app.ctl.wait_for(lambda s: s["screen"] == "settings", 10, description="settings")
    time.sleep(0.4)
    app.ctl.send("wheel 0 -1 12")
    time.sleep(0.5)
    app.ctl.click("hdrToneMapping-auto")
    app.ctl.click("subtitleSize-normal")
    app.ctl.click("subtitleBackground-translucent")
    app.ctl.click("subtitlePosition-bottom")
    app.ctl.wait_for(
        lambda s: s["settings"]["hdrToneMapping"] == "auto"
        and s["settings"]["subtitleSize"] == "normal"
        and s["settings"]["subtitleBackground"] == "translucent"
        and s["settings"]["subtitlePosition"] == "bottom", 10,
        description="playback appearance reset")

    warnings = [line for line in app.log_text().splitlines()
                if ".qml" in line.lower()
                and ("warning" in line.lower() or "error" in line.lower())]
    check("no QML warnings in playback parity", not warnings, warnings)


def seekbar_section(app: RilfinApp) -> None:
    # Open a movie from a library so this works even when the rotating hero
    # happens to be a series (which needs an episode before playing).
    open_library(app, "English")
    app.ctl.key("Home")
    time.sleep(0.5)
    app.ctl.key("Return")
    app.ctl.wait_for(lambda s: s["detailVisible"] and s["detailPlayLabel"], 30,
                     description="movie detail")
    time.sleep(0.5)
    app.ctl.key("Return")
    time.sleep(0.6)
    if app.ctl.state().get("detailResumeDialog"):
        # Start from the beginning so the seek target is a real jump forward.
        app.ctl.click("startOverButton")
    state = app.ctl.wait_for(
        lambda s: s["player"]["active"] and not s["player"]["loading"]
        and s["player"]["duration"] > 0, 30, description="playback")
    app.ctl.wait_for(lambda s: s["player"]["position"] > 5, 20, description="position")

    def fill_matches_position(state: dict) -> tuple[bool, float, float]:
        player = state["player"]
        bar = state.get("seekBar", {})
        duration = player["duration"]
        expected = player["position"] / duration if duration > 0 else 0.0
        return (abs(bar.get("fillFraction", -1) - expected) <= 0.01,
                bar.get("fillFraction"), expected)

    # Hovering across the bar must never move the accent fill.
    for fraction in (0.15, 0.5, 0.85):
        app.ctl.pointer("hover", "seekBar", fraction, 0.5)
        time.sleep(0.1)
        state = app.ctl.state()
        ok, fill, expected = fill_matches_position(state)
        bar = state.get("seekBar", {})
        check(f"seek fill stays at playback position while hovering at {fraction:.2f}",
              ok and bar.get("hovering") and not bar.get("scrubbing"),
              (fill, expected, bar))
        check(f"hover preview follows the pointer at {fraction:.2f}",
              abs(bar.get("previewFraction", -1) - fraction) <= 0.02,
              bar.get("previewFraction"))

    app.ctl.pointer("leave", "seekBar", 0.5, 0.5)
    time.sleep(0.1)
    state = app.ctl.state()
    ok, fill, expected = fill_matches_position(state)
    check("leaving the bar without pressing changes nothing", ok,
          (fill, expected, state.get("seekBar")))

    # Press and drag: the fill follows the pointer while the button is held.
    app.ctl.pointer("press", "seekBar", 0.2, 0.5)
    time.sleep(0.1)
    state = app.ctl.state()
    bar = state.get("seekBar", {})
    check("pressing shows scrubbing at the pointer",
          bar.get("scrubbing") and abs(bar.get("fillFraction", -1) - 0.2) <= 0.02,
          bar)
    for fraction in (0.45, 0.7):
        app.ctl.pointer("move", "seekBar", fraction, 0.5)
        time.sleep(0.1)
        bar = app.ctl.state().get("seekBar", {})
        check(f"drag fill follows the pointer at {fraction:.2f}",
              abs(bar.get("fillFraction", -1) - fraction) <= 0.02, bar)

    before_seek = app.ctl.state()["player"]["position"]
    duration = app.ctl.state()["player"]["duration"]
    app.ctl.pointer("release", "seekBar", 0.7, 0.5)
    state = app.ctl.wait_for(
        lambda s: s["player"]["position"] >= duration * 0.6
        and not s.get("seekBar", {}).get("scrubbing", False),
        20, description="seek after release")
    check("releasing after a drag seeks once",
          state["player"]["position"] > before_seek + 1
          and abs(state["player"]["position"] / duration - 0.7) < 0.2,
          (before_seek, state["player"]["position"], duration))
    ok, fill, expected = fill_matches_position(state)
    check("seek fill returns to real playback after release", ok, (fill, expected))

    app.ctl.key("Escape")
    app.ctl.wait_for(lambda s: not s["player"]["active"], 20,
                     description="player closed")

    warnings = [line for line in app.log_text().splitlines()
                if ".qml" in line.lower()
                and ("warning" in line.lower() or "error" in line.lower())]
    check("seek bar has no QML warnings", not warnings, warnings)


def open_library(app: RilfinApp, name: str) -> dict:
    state = wait_home(app)
    library = next((item for item in state["libraries"] if item["name"] == name), None)
    if library is None and state["libraries"]:
        library = state["libraries"][0]
    if library is None:
        raise RilfinControlError("no libraries available")
    app.ctl.click("rail-" + library["id"])
    app.ctl.wait_for(
        lambda s: s["library"]["id"] == library["id"]
        and s["library"]["itemCount"] > 0, 30, description="library load")
    return library


def milestone3_section(app: RilfinApp) -> None:
    state = wait_home(app)
    time.sleep(5)
    state = app.ctl.state()
    all_libraries = state.get("allLibraries", [])
    check("library counts resolved",
          all(library.get("itemCount", -1) >= 0 for library in all_libraries),
          [(library["name"], library.get("itemCount")) for library in all_libraries])
    zero_ids = {library["id"] for library in all_libraries
                if library.get("itemCount", -1) == 0}
    visible_ids = {library["id"] for library in state["libraries"]}
    check("empty libraries are hidden from the rail",
          zero_ids.isdisjoint(visible_ids), (zero_ids, visible_ids))
    app.shot("m3-home-full.png")

    app.ctl.click("rail-favorites")
    app.ctl.wait_for(lambda s: s["screen"] == "favorites", 10,
                     description="favorites screen")
    time.sleep(1)
    app.shot("m3-favorites.png")
    app.ctl.click("rail-home")
    app.ctl.wait_for(lambda s: s["screen"] == "home", 10, description="home")

    app.ctl.hover("rail-home")
    time.sleep(0.3)
    for _ in range(6):
        app.ctl.key("Down")
        time.sleep(0.4)
        if app.ctl.state().get("homeFocusRow", -1) >= 0:
            break
    check("home row receives keyboard focus",
          app.ctl.state().get("homeFocusRow", -1) >= 0,
          app.ctl.state().get("homeFocusRow"))
    before_index = app.ctl.state().get("heroIndex", 0)
    time.sleep(9)
    after_index = app.ctl.state().get("heroIndex", 0)
    check("hero rotates while it is not focused", after_index != before_index,
          (before_index, after_index))
    app.ctl.key("Up")
    time.sleep(0.5)
    app.shot("m3-home-rail.png")

    open_library(app, "English")
    app.ctl.key("Home")
    time.sleep(0.5)
    app.ctl.key("Return")
    state = app.ctl.wait_for(
        lambda s: s["detailVisible"] and len(s.get("detailCast", [])) > 0
        and s.get("detailSimilarCount", 0) > 0, 30, description="movie detail")
    roles = [person.get("role", "") for person in state.get("detailCast", [])]
    check("detail cast is populated", len(roles) > 0, len(roles))
    check("directors and writers are labelled",
          any("Director" in role for role in roles)
          and any("Writer" in role for role in roles), roles[:4])
    check("detail similar row is populated", state.get("detailSimilarCount", 0) > 0,
          state.get("detailSimilarCount"))
    time.sleep(2)
    app.shot("m3-detail-movie.png")

    first_person = state["detailCast"][0]
    app.ctl.click("castItem0")
    state = app.ctl.wait_for(
        lambda s: s["personVisible"] and s.get("personTitlesCount", 0) > 0, 30,
        description="person page")
    check("person page opens with titles",
          state.get("personName") == first_person.get("name"),
          (state.get("personName"), first_person.get("name")))
    time.sleep(2)
    app.shot("m3-person.png")
    app.ctl.key("Escape")
    state = app.ctl.wait_for(
        lambda s: not s["personVisible"] and s["detailVisible"], 10,
        description="person back to detail")
    check("person back restores detail focus",
          "DetailScreen" in state.get("focus", ""), state.get("focus"))

    old_item = state.get("detailItemId")
    app.ctl.key("Down")
    time.sleep(0.8)
    app.shot("m3-detail-sections.png")
    app.ctl.key("Return")
    state = app.ctl.wait_for(
        lambda s: s["detailVisible"] and s.get("detailItemId") != old_item, 30,
        description="similar title detail")
    check("similar row opens a detail page", state.get("detailItemId") != old_item,
          (old_item, state.get("detailItemId")))
    app.ctl.key("Escape")
    app.ctl.wait_for(lambda s: not s["detailVisible"], 20,
                     description="similar back")

    app.ctl.click("rail-search")
    app.ctl.wait_for(lambda s: s["screen"] == "search", 10, description="search")
    app.ctl.click("searchField")
    app.ctl.text("black clover")
    app.ctl.wait_for(lambda s: s["search"]["resultCount"] > 0, 20,
                     description="series search")
    app.ctl.key("Down")
    time.sleep(0.5)
    app.ctl.key("Return")
    state = app.ctl.wait_for(
        lambda s: s["detailVisible"] and s.get("detailType") == "Series"
        and s.get("detailSeasonCount", 0) > 0 and s.get("detailEpisodeCount", 0) > 0,
        40, description="series detail")
    check("series detail has seasons and episodes",
          state.get("detailEpisodeCount", 0) > 0,
          (state.get("detailSeasonCount"), state.get("detailEpisodeCount")))
    time.sleep(2)
    app.shot("m3-detail-series.png")
    app.ctl.send("wheel 0 -1 20")
    time.sleep(1)
    app.shot("m3-detail-series-sections.png")
    app.ctl.key("Escape")
    app.ctl.wait_for(lambda s: not s["detailVisible"], 20,
                     description="series back")

    app.ctl.click("rail-settings")
    app.ctl.wait_for(lambda s: s["screen"] == "settings", 10,
                     description="settings")
    app.ctl.send("wheel 0 -1 40")
    time.sleep(1.5)
    app.shot("m3-settings-libraries.png")
    state = app.ctl.state()
    library = state["libraries"][0] if state.get("libraries") else None
    if library is not None:
        app.ctl.click("libraryToggle-" + library["id"])
        state = app.ctl.wait_for(
            lambda s: all(item["id"] != library["id"] for item in s["libraries"]),
            10, description="library hidden")
        check("library hiding updates the rail",
              library["id"] in state.get("hiddenLibraries", []),
              state.get("hiddenLibraries"))
        app.shot("m3-settings-hidden.png")
        app.ctl.click("libraryToggle-" + library["id"])
        state = app.ctl.wait_for(
            lambda s: any(item["id"] == library["id"] for item in s["libraries"]),
            10, description="library restored")
        check("library hiding is reversible", any(
            item["id"] == library["id"] for item in state["libraries"]))

    warnings = [line for line in app.log_text().splitlines()
                if ".qml" in line.lower()
                and ("warning" in line.lower() or "error" in line.lower())]
    check("milestone 3 has no QML warnings", not warnings, warnings)


def milestone32_section(app: RilfinApp) -> None:
    app.ctl.resize(1920, 1080)
    state = wait_home(app)
    time.sleep(5)
    state = app.ctl.state()

    # Check library distinct icons. Anime Shows is hidden while it is empty,
    # so only assert the libraries the server actually reports.
    lib_icons = {lib["name"]: lib["iconKind"] for lib in state.get("libraries", [])}
    icons_ok = (lib_icons.get("English") == "film-slate"
                and lib_icons.get("Series") == "television-simple"
                and lib_icons.get("Collections", "stack") == "stack"
                and lib_icons.get("Anime Shows", "sparkle") == "sparkle")
    check("distinct library icons resolved", icons_ok, lib_icons)

    # Check default Midnight theme tokens via state
    theme_state = state.get("theme", {})
    check("default theme is midnight",
          theme_state.get("themeId") == "midnight"
          and theme_state.get("background") == "#08090B"
          and theme_state.get("windowColor") == "#08090B",
          theme_state)

    # Helper to capture Home, Library (focused poster), Detail for a given theme
    def capture_theme_views(theme_id: str, expected_bg: str) -> None:
        app.ctl.click("rail-settings")
        app.ctl.wait_for(lambda s: s["screen"] == "settings", 10, description="settings")
        time.sleep(0.6)
        app.ctl.click(f"themeCard-{theme_id}")
        s = app.ctl.wait_for(
            lambda st: st.get("theme", {}).get("themeId") == theme_id
            and st.get("theme", {}).get("windowColor") == expected_bg,
            10, description=f"theme {theme_id}")
        check(f"live theme switch to {theme_id}",
              s["theme"]["background"] == expected_bg
              and s["theme"]["windowColor"] == expected_bg,
              (s["theme"]["background"], s["theme"]["windowColor"], s["theme"]["accent"]))
        if theme_id == "catppuccin-mocha":
            time.sleep(0.5)
            app.shot("m32-settings-appearance.png")

        # Home screenshot
        app.ctl.click("rail-home")
        app.ctl.wait_for(lambda st: st["screen"] == "home", 10, description="home")
        app.ctl.send("wheel 0 100 40")
        time.sleep(1.5)
        app.shot(f"m32-{theme_id}-home.png")

        # Library with focused poster
        open_library(app, "English")
        app.ctl.key("Home")
        time.sleep(1.2)
        app.shot(f"m32-{theme_id}-library.png")

        # Detail
        app.ctl.key("Return")
        app.ctl.wait_for(lambda st: st["detailVisible"] and st.get("detailPlayLabel"),
                         30, description="detail")
        time.sleep(1.5)
        app.shot(f"m32-{theme_id}-detail.png")
        app.ctl.key("Escape")
        app.ctl.wait_for(lambda st: not st["detailVisible"], 20, description="detail back")

    capture_theme_views("midnight", "#08090B")
    capture_theme_views("catppuccin-mocha", "#1E1E2E")
    capture_theme_views("tokyo-night", "#1A1B26")
    capture_theme_views("catppuccin-latte", "#EFF1F5")

    # Test scroll speed setting changes wheel step
    app.ctl.click("rail-settings")
    app.ctl.wait_for(lambda s: s["screen"] == "settings", 10, description="settings")
    time.sleep(0.5)
    # The reset button sits just below the first viewport; nudge it into view.
    app.ctl.send("wheel 0 -1 3")
    time.sleep(0.5)
    app.ctl.click("resetAppearanceButton")
    app.ctl.wait_for(lambda s: s["settings"]["theme"] == "midnight"
                     and s["settings"]["scrollSpeed"] == "normal",
                     10, description="reset appearance")

    def measure_home_wheel_step(speed: str) -> float:
        app.ctl.click("rail-settings")
        app.ctl.wait_for(lambda s: s["screen"] == "settings", 10, description="settings")
        time.sleep(0.5)
        app.ctl.click(f"scrollSpeed-{speed}")
        app.ctl.wait_for(lambda s: s["settings"]["scrollSpeed"] == speed,
                         10, description=f"scroll speed {speed}")
        app.ctl.click("rail-home")
        app.ctl.wait_for(lambda s: s["screen"] == "home", 10, description="home")
        app.ctl.send("wheel 0 100 40")
        time.sleep(0.4)
        before = app.ctl.state().get("homeScroll", {}).get("contentY", 0.0)
        app.ctl.send("wheel 0 -1 1")
        time.sleep(0.3)
        after = app.ctl.state().get("homeScroll", {}).get("contentY", 0.0)
        return after - before

    step_slow = measure_home_wheel_step("slow")
    step_normal = measure_home_wheel_step("normal")
    step_fast = measure_home_wheel_step("fast")
    check("scroll speed setting changes wheel step (slow < normal < fast)",
          150 < step_slow < step_normal < step_fast
          and abs(step_normal - step_slow * 2) < 20
          and abs(step_fast - step_normal * 1.5) < 20,
          (step_slow, step_normal, step_fast))

    # Test library icon picker in Settings -> Libraries and config persistence
    app.ctl.click("rail-settings")
    app.ctl.wait_for(lambda s: s["screen"] == "settings", 10, description="settings")
    app.ctl.send("wheel 0 -1 40")
    time.sleep(0.6)
    state = app.ctl.state()
    target_lib = next((lib for lib in state["libraries"] if lib["name"] == "English"),
                      state["libraries"][0])
    lib_id = target_lib["id"]
    orig_icon = target_lib["iconKind"]
    app.ctl.click(f"libraryIconButton-{lib_id}")
    time.sleep(0.3)
    app.ctl.click(f"libraryIcon-{lib_id}-popcorn")
    state = app.ctl.wait_for(
        lambda s: s.get("libraryIcons", {}).get(lib_id) == "popcorn",
        10, description="library icon updated")
    check("icon picker updates library icon live",
          state.get("libraryIcons", {}).get(lib_id) == "popcorn",
          state.get("libraryIcons"))
    config_file = app.root / "config/rilfin/config.json"
    persisted = json.loads(config_file.read_text()) if config_file.exists() else {}
    check("icon picker persists in config.json",
          persisted.get("libraryIcons", {}).get(lib_id) == "popcorn",
          persisted.get("libraryIcons"))
    # Restore icon and default appearance
    app.ctl.click(f"libraryIconButton-{lib_id}")
    time.sleep(0.3)
    app.ctl.click(f"libraryIcon-{lib_id}-{orig_icon}")
    app.ctl.wait_for(
        lambda s: s.get("libraryIcons", {}).get(lib_id) == orig_icon,
        10, description="library icon restored")
    app.ctl.send("wheel 0 100 40")
    time.sleep(0.5)
    app.ctl.send("wheel 0 -1 3")
    time.sleep(0.4)
    app.ctl.click("resetAppearanceButton")
    app.ctl.wait_for(lambda s: s["settings"]["scrollSpeed"] == "normal",
                     10, description="appearance restored")

    warnings = [line for line in app.log_text().splitlines()
                if ".qml" in line.lower()
                and ("warning" in line.lower() or "error" in line.lower())]
    check("milestone 3.2 has no QML warnings", not warnings, warnings)


def images_section(app: RilfinApp) -> None:
    state = wait_home(app, 10)
    app.ctl.resize(1920, 1080)
    time.sleep(3)
    state = app.ctl.state()
    if not state.get("exposed") or not state.get("windowActive"):
        print("SKIP visible artwork check: window is not visible/focused; "
              "run this section with Rilfin on the active workspace")
        return
    stats = app.ctl.send("artworkStats")
    check("visible artwork rendered", stats.get("ok")
          and stats.get("meanLuma", 0) > 0.02
          and stats.get("nonBlackRatio", 0) > 0.5, stats)
    app.ctl.send("framePump on")
    time.sleep(2)
    stats = app.ctl.send("artworkStats")
    check("artwork stays rendered after redraw", stats.get("ok")
          and stats.get("meanLuma", 0) > 0.02, stats)
    app.ctl.send("framePump off")


def ux_section(app: RilfinApp) -> None:
    wait_home(app)
    app.ctl.logout()
    app.ctl.wait_for(lambda s: not s["auth"]["authenticated"], 15,
                     description="login screen")
    time.sleep(1)

    for object_name, role, name, password in (
            ("serverFieldInput", 42, "Server", False),
            ("usernameFieldInput", 42, "Username", False),
            ("passwordFieldInput", 42, "", True),
            ("connectButton", 43, "Connect", False)):
        info = app.ctl.send(f"accessibility {object_name}")
        check(f"{object_name} accessibility", info.get("ok")
              and info.get("role") == role and info.get("name") == name
              and bool(info.get("passwordEdit")) == password, info)

    app.ctl.click("usernameFieldInput")
    app.ctl.send("text clip")
    app.ctl.send("key Ctrl+A")
    app.ctl.send("key Ctrl+C")
    app.ctl.send("key Backspace")
    app.ctl.send("key Ctrl+V")
    time.sleep(0.3)
    check("text field copy/paste", "clip" in app.ctl.state().get("focus", ""),
          app.ctl.state().get("focus"))

    app.ctl.click("usernameFieldInput")
    app.ctl.send("text rilfin-user")
    app.ctl.click("passwordFieldInput")
    app.ctl.send("text rilfin-pass")
    app.ctl.click("usernameFieldInput")
    app.ctl.key("Tab")
    time.sleep(0.2)
    check("tab reaches password field",
          "passwordFieldInput" in app.ctl.state().get("focus", ""),
          app.ctl.state().get("focus"))
    app.ctl.key("Tab")
    time.sleep(0.2)
    check("tab reaches enabled connect button",
          "connectButton" in app.ctl.state().get("focus", ""),
          app.ctl.state().get("focus"))
    app.ctl.key("Shift+Tab")
    time.sleep(0.2)
    check("shift-tab returns to password field",
          "passwordFieldInput" in app.ctl.state().get("focus", ""),
          app.ctl.state().get("focus"))

    for field in ("usernameFieldInput", "passwordFieldInput"):
        app.ctl.click(field)
        app.ctl.key("Ctrl+A")
        app.ctl.key("Backspace")
    app.ctl.login(*test_credentials())
    app.ctl.wait_for(lambda s: s["auth"]["authenticated"] and not s["detailVisible"],
                     45, 0.5, "home after login")
    time.sleep(2)
    hero = app.ctl.send("accessibility heroPlayButton")
    check("hero play button accessibility", hero.get("ok")
          and hero.get("role") == 43
          and hero.get("name") in ("Play", "Resume"), hero)

    state = open_hero_detail(app)
    check("detail opened", state.get("detailVisible"))
    back = app.ctl.send("accessibility detailBackButton")
    check("detail back button accessibility", back.get("ok")
          and back.get("role") == 43 and back.get("activeFocus") is not True, back)
    app.ctl.key("Escape")
    app.ctl.wait_for(lambda s: not s["detailVisible"], 20, description="home back")

    app.ctl.click("rail-search")
    app.ctl.wait_for(lambda s: s["screen"] == "search", 15, description="search")
    time.sleep(1)
    search = app.ctl.send("accessibility searchFieldInput")
    check("search field accessibility", search.get("ok")
          and search.get("role") == 42 and search.get("name") == "Search", search)


def memory_section(app: RilfinApp) -> None:
    wait_home(app)
    app.ctl.resize(1920, 1080)
    time.sleep(3)
    state = app.ctl.state()
    cache = state.get("imageCache", {})
    memory = state.get("memory", {})
    check("image cache limit is 12 MiB", cache.get("limitKb") == 12 * 1024,
          cache.get("limitKb"))
    check("image cache stays within its limit",
          cache.get("costKb", 0) <= cache.get("limitKb", 0), cache)
    check("trickplay cache limit is 24 MiB", cache.get("trickplayLimitKb") == 24 * 1024,
          cache.get("trickplayLimitKb"))
    check("trickplay cache is empty while not playing",
          cache.get("trickplayCostKb") == 0, cache)

    before = memory.get("pssKb", 0)
    time.sleep(20)
    after_state = app.ctl.state()
    after = after_state.get("memory", {}).get("pssKb", 0)
    growth = after - before
    print("PSS", before, "->", after, "growth", growth, "kB over 20 s")
    check("idle PSS does not grow unbounded", growth < 20 * 1024, growth)

    for _ in range(8):
        app.ctl.send("wheel 0 -120 1")
        time.sleep(0.15)
    time.sleep(3)
    state = app.ctl.state()
    cache = state.get("imageCache", {})
    check("image cache stays within its limit while scrolling",
          cache.get("costKb", 0) <= cache.get("limitKb", 0), cache)
    check("trickplay cache stays empty while scrolling",
          cache.get("trickplayCostKb") == 0, cache)



def playlists_section(app: RilfinApp) -> None:
    created: dict[str, str | None] = {"id": None}
    try:
        _playlists_section(app, created)
    finally:
        if created.get("id"):
            server_delete_item(app, created["id"])


def _playlists_section(app: RilfinApp, created: dict[str, str | None]) -> None:
    state = wait_home(app)
    libraries = state.get("libraries", [])
    library = next((item for item in libraries if item.get("name") == "English"), None)
    if library is None and libraries:
        library = libraries[0]
    check("playlists: library available", library is not None,
          [item.get("name") for item in libraries])
    if library is None:
        return

    app.ctl.click("rail-playlists")
    state = app.ctl.wait_for(lambda s: s["screen"] == "playlists", 20,
                             description="playlists screen")
    check("playlists screen opens", state["screen"] == "playlists", state["screen"])
    app.shot("m6-playlists.png")

    name = f"Rilfin UI playlist {int(time.time())}"
    app.ctl.click("newPlaylistButton")
    time.sleep(0.5)
    app.ctl.text(name)
    app.ctl.click("createPlaylistButton")
    state = app.ctl.wait_for(
        lambda s: any(item["name"] == name for item in s["playlists"]["items"]),
        25, description="playlist created")
    created_item = next(item for item in state["playlists"]["items"]
                        if item["name"] == name)
    playlist_id = created_item["id"]
    created["id"] = playlist_id
    check("playlist created via UI", bool(playlist_id), created_item)
    app.shot("m6-playlists-created.png")

    app.ctl.click("tile-" + playlist_id)
    state = app.ctl.wait_for(
        lambda s: s["playlistVisible"]
        and s["playlists"]["playlistId"] == playlist_id, 20,
        description="playlist open")
    check("new playlist is empty", state["playlists"]["entries"] == 0,
          state["playlists"])
    app.shot("m6-playlist-empty.png")
    app.ctl.click("playlistBackButton")
    app.ctl.wait_for(lambda s: not s["playlistVisible"], 10,
                     description="playlist back")

    app.ctl.click("rail-" + library["id"])
    state = app.ctl.wait_for(
        lambda s: s["library"]["id"] == library["id"]
        and s["library"]["itemCount"] >= 2, 30, description="library for playlists")
    item_ids = state["library"]["itemIds"][:2]
    check("playlists: two library items", len(item_ids) == 2, item_ids)

    for position, item_id in enumerate(item_ids):
        if position > 0:
            app.ctl.key("Right")
            time.sleep(0.4)
        app.ctl.key("Return")
        app.ctl.wait_for(lambda s, item_id=item_id: s["detailVisible"]
                         and s.get("detailItemId") == item_id, 20,
                         description="detail for playlist add")
        app.ctl.click("detailPlaylistButton")
        time.sleep(0.6)
        options = app.ctl.state()["playlists"]["items"]
        option_index = next((index for index, option in enumerate(options)
                             if option["id"] == playlist_id), -1)
        check("playlist appears in add menu", option_index >= 0, options)
        if position == 0:
            app.shot("m6-add-to-playlist.png")
        if option_index < 0:
            app.ctl.key("Escape")
            app.ctl.wait_for(lambda s: not s["detailVisible"], 10,
                             description="detail back")
            continue
        app.ctl.click(f"addToPlaylistOption{option_index}")
        time.sleep(1.0)
        app.ctl.key("Escape")
        app.ctl.wait_for(lambda s: not s["detailVisible"], 10,
                         description="detail back after add")

    app.ctl.click("rail-playlists")
    app.ctl.wait_for(lambda s: s["screen"] == "playlists", 15,
                     description="playlists screen again")
    app.ctl.click("tile-" + playlist_id)
    state = app.ctl.wait_for(
        lambda s: s["playlistVisible"] and s["playlists"]["entries"] == 2, 25,
        description="playlist entries")
    check("playlist has two entries", state["playlists"]["entries"] == 2,
          state["playlists"])
    check("playlist entries are in order",
          state["playlists"]["entryIds"] == item_ids,
          (state["playlists"]["entryIds"], item_ids))

    app.ctl.click("playlistPlayAllButton")
    state = app.ctl.wait_for(
        lambda s: s["player"]["active"] and s["player"]["queueActive"]
        and s["player"]["queueCount"] == 2, 30, description="playlist playback")
    check("play all starts the playlist queue",
          state["player"]["queueActive"] and state["player"]["queueCount"] == 2,
          state["player"])
    check("queue starts at the first entry", state["player"]["queueIndex"] == 0,
          state["player"]["queueIndex"])
    app.ctl.wait_for(lambda s: s["player"]["position"] > 1, 25,
                     description="queue playback position")
    app.ctl.key("PageDown")
    state = app.ctl.wait_for(
        lambda s: s["player"]["queueIndex"] == 1
        and s["player"]["itemId"] == item_ids[1], 30,
        description="queue next")
    check("queue advances to the next entry", state["player"]["queueIndex"] == 1,
          state["player"])
    app.ctl.key("Escape")
    state = app.ctl.wait_for(lambda s: not s["player"]["active"], 20,
                             description="queue playback closed")
    check("queue playback closes", not state["player"]["active"])
    check("playlist screen remains open", state["playlistVisible"],
          state["playlistVisible"])
    app.shot("m6-playlist-after-playback.png")

    app.ctl.resize(960, 1056)
    time.sleep(1.5)
    app.shot("m6-playlist-960.png")
    app.ctl.resize(1920, 1080)
    time.sleep(1.5)

    app.ctl.click("playlistMoveDownButton")
    state = app.ctl.wait_for(
        lambda s: s["playlists"]["entryIds"][:2] == [item_ids[1], item_ids[0]],
        25, description="playlist move down")
    check("playlist move down", state["playlists"]["entryIds"][:2]
          == [item_ids[1], item_ids[0]], state["playlists"]["entryIds"])

    app.ctl.click("playlistMoveUpButton")
    state = app.ctl.wait_for(
        lambda s: s["playlists"]["entryIds"][:2] == item_ids, 25,
        description="playlist move up")
    check("playlist move up", state["playlists"]["entryIds"][:2] == item_ids,
          state["playlists"]["entryIds"])

    app.ctl.click("playlistRemoveButton")
    state = app.ctl.wait_for(lambda s: s["playlists"]["entries"] == 1, 25,
                             description="playlist remove")
    check("playlist remove", state["playlists"]["entries"] == 1,
          state["playlists"])
    app.shot("m6-playlist-one-item.png")

    app.ctl.click("playlistDeleteButton")
    time.sleep(0.5)
    app.ctl.click("confirmDeletePlaylistButton")
    state = app.ctl.wait_for(
        lambda s: not s["playlistVisible"]
        and not any(item["id"] == playlist_id for item in s["playlists"]["items"]),
        25, description="playlist delete")
    check("playlist delete returns to the list", not state["playlistVisible"],
          state["playlists"])
    check("deleted playlist is gone",
          not any(item["id"] == playlist_id for item in state["playlists"]["items"]),
          state["playlists"]["items"])
    created["id"] = None

    warnings = [line for line in app.log_text().splitlines()
                if ".qml" in line.lower()
                and ("warning" in line.lower() or "error" in line.lower())]
    check("playlists have no QML warnings", not warnings, warnings)




def refresh_section(app: RilfinApp) -> None:
    state = wait_home(app)
    check("live updates are connected", state.get("live", {}).get("connected") is True,
          state.get("live"))

    home_revision = state["homeRevision"]
    home_rows = state.get("homeRowCount", 0)
    app.ctl.key("R")
    try:
        state = app.ctl.wait_for(lambda s: s["homeRevision"] > home_revision, 15,
                                 description="home refresh")
    except RilfinControlError:
        app.ctl.click("rail-home")
        time.sleep(0.5)
        app.ctl.key("R")
        state = app.ctl.wait_for(lambda s: s["homeRevision"] > home_revision, 15,
                                 description="home refresh retry")
    check("R refreshes Home", state["homeRevision"] > home_revision,
          (home_revision, state["homeRevision"]))
    check("Home refresh keeps the same rows",
          state.get("homeRowCount", 0) == home_rows,
          (home_rows, state.get("homeRowCount")))

    library = next((item for item in state["libraries"] if item["name"] == "English"),
                   state["libraries"][0] if state["libraries"] else None)
    check("refresh: library available", library is not None)
    if library is None:
        return

    app.ctl.click("rail-" + library["id"])
    state = app.ctl.wait_for(
        lambda s: s["library"]["id"] == library["id"]
        and s["library"]["itemCount"] >= 3, 30, description="library for refresh")
    initial_revision = state["library"]["revision"]
    anchor_id = state["library"]["itemIds"][2]
    app.ctl.key("Right")
    app.ctl.key("Right")
    state = app.ctl.wait_for(lambda s: s.get("libraryFocusIndex") == 2, 5,
                             description="library focus")
    check("library focus moved to the third tile",
          state.get("libraryFocusIndex") == 2, state.get("libraryFocusIndex"))

    app.ctl.click("libraryRefreshButton")
    state = app.ctl.wait_for(
        lambda s: s["library"]["revision"] > initial_revision, 20,
        description="library refresh")
    check("refresh button reloads the library",
          state["library"]["revision"] > initial_revision,
          (initial_revision, state["library"]["revision"]))
    check("library focus survives refresh",
          state.get("libraryFocusIndex") == 2, state.get("libraryFocusIndex"))
    check("library titles survive refresh",
          state["library"]["itemIds"][2] == anchor_id,
          (state["library"]["itemIds"][:3], anchor_id))
    app.shot("m7-library-refresh.png")

    key_revision = state["library"]["revision"]
    app.ctl.key("R")
    state = app.ctl.wait_for(
        lambda s: s["library"]["revision"] > key_revision, 20,
        description="library R refresh")
    check("R refreshes the library",
          state["library"]["revision"] > key_revision,
          (key_revision, state["library"]["revision"]))

    app.ctl.key("Down")
    time.sleep(0.5)
    app.ctl.key("Return")
    state = app.ctl.wait_for(
        lambda s: s["detailVisible"] and bool(s.get("detailItemId"))
        and s.get("detailRevision", 0) > 0, 20,
        description="detail for live refresh")
    item_id = state["detailItemId"]
    favorite = state.get("detailFavorite", False)
    detail_revision = state["detailRevision"]
    path = (f"/UserFavoriteItems/{item_id}?userId="
            f"{server_config(app).get('userId', '')}")
    changed = server_call(app, path, "DELETE" if favorite else "POST")
    check("out-of-band user data change", changed, (item_id, favorite))
    if changed:
        try:
            state = app.ctl.wait_for(
                lambda s: s["detailRevision"] > detail_revision, 15,
                description="detail live refresh")
            check("live event refreshes the open detail",
                  state["detailRevision"] > detail_revision,
                  (detail_revision, state["detailRevision"]))
        finally:
            server_call(app, path, "POST" if favorite else "DELETE")
    app.ctl.key("Escape")
    app.ctl.wait_for(lambda s: not s["detailVisible"], 20,
                     description="detail back after refresh")

    warnings = [line for line in app.log_text().splitlines()
                if ".qml" in line.lower()
                and ("warning" in line.lower() or "error" in line.lower())]
    check("refresh has no QML warnings", not warnings, warnings)


def collections_section(app: RilfinApp) -> None:
    state = wait_home(app)
    library = next((item for item in state.get("libraries", [])
                    if item.get("collectionType") == "boxsets"), None)
    if library is None:
        print("SKIP collections: this server has no box set library")
        return

    app.ctl.click("rail-" + library["id"])
    state = app.ctl.wait_for(
        lambda s: s["library"]["id"] == library["id"]
        and s["library"]["itemCount"] > 0, 30, description="collections library")
    check("collections grid loaded", state["library"]["itemCount"] > 0,
          state["library"])

    app.ctl.key("Return")
    state = app.ctl.wait_for(
        lambda s: s["detailVisible"] and s["detailType"] == "BoxSet"
        and s["detailCollectionCount"] > 0, 30, description="box set detail")
    check("box set detail loads its titles",
          state["detailCollectionCount"] > 0, state["detailCollectionCount"])
    check("box set play targets its first title", state["detailPlayEnabled"] is True,
          state)
    app.shot("m6-collection-detail.png")

    first_item = state["detailCollectionIds"][0]
    app.ctl.click("detailPlayButton")
    state = app.ctl.wait_for(
        lambda s: s["player"]["active"] and s["player"]["itemId"] == first_item,
        30, description="box set playback")
    check("box set play starts the first title", state["player"]["itemId"] == first_item,
          state["player"]["itemId"])
    app.ctl.key("Escape")
    app.ctl.wait_for(lambda s: not s["player"]["active"], 20,
                     description="box set playback closed")
    app.ctl.wait_for(lambda s: s["detailVisible"]
                     and s["detailCollectionCount"] > 0, 20,
                     description="box set detail restored")

    app.ctl.key("Down")
    time.sleep(0.5)
    app.ctl.key("Return")
    state = app.ctl.wait_for(
        lambda s: s["detailVisible"] and s["detailItemId"] == first_item,
        30, description="collection item detail")
    check("collection title opens from the box set", state["detailItemId"] == first_item,
          state["detailItemId"])
    app.ctl.key("Escape")
    app.ctl.wait_for(lambda s: not s["detailVisible"], 20,
                     description="collection detail back")

    warnings = [line for line in app.log_text().splitlines()
                if ".qml" in line.lower()
                and ("warning" in line.lower() or "error" in line.lower())]
    check("collections have no QML warnings", not warnings, warnings)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("section", nargs="?", default="library",
                        choices=["library", "search", "settings", "player", "scroll",
                                 "focus", "mpris", "favorites", "seekbar", "milestone3",
                                 "milestone32", "memory", "ux", "images",
                                 "playbackParity", "playlists", "collections", "refresh",
                                 "upNext", "skip", "queueModes", "remoteSubtitles",
                                 "subtitleAutoSelect", "filters", "ratings"])
    parser.add_argument("--binary", type=Path,
                        default=Path(os.environ.get("RILFIN_BINARY", DEFAULT_BINARY)))
    args = parser.parse_args()

    app = RilfinApp(args.binary)
    try:
        if args.section == "library":
            library_section(app)
        elif args.section == "filters":
            filters_section(app)
        elif args.section == "ratings":
            ratings_section(app)
        elif args.section == "scroll":
            scroll_section(app)
        elif args.section == "focus":
            focus_section(app)
        elif args.section == "mpris":
            mpris_section(app)
        elif args.section == "favorites":
            favorites_section(app)
        elif args.section == "search":
            search_section(app)
        elif args.section == "settings":
            settings_section(app)
        elif args.section == "player":
            player_section(app)
        elif args.section == "seekbar":
            seekbar_section(app)
        elif args.section == "playbackParity":
            playback_parity_section(app)
        elif args.section == "upNext":
            up_next_section(app)
        elif args.section == "skip":
            skip_segments_section(app)
        elif args.section == "queueModes":
            queue_modes_section(app)
        elif args.section == "remoteSubtitles":
            remote_subtitles_section(app)
        elif args.section == "subtitleAutoSelect":
            subtitle_autoselect_section(app)
        elif args.section == "milestone3":
            milestone3_section(app)
        elif args.section == "milestone32":
            milestone32_section(app)
        elif args.section == "memory":
            memory_section(app)
        elif args.section == "ux":
            ux_section(app)
        elif args.section == "images":
            images_section(app)
        elif args.section == "playlists":
            playlists_section(app)
        elif args.section == "collections":
            collections_section(app)
        elif args.section == "refresh":
            refresh_section(app)
    finally:
        app.close()

    print("FAILURES", FAILURES)
    return 1 if FAILURES else 0


if __name__ == "__main__":
    sys.exit(main())
