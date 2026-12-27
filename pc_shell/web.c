/* The browser's side of things. See web.h. */
#include "web.h"

#include <emscripten.h>

EM_JS(void, web_fetch, (const char *path), {
    var name = UTF8ToString(path);

    try {
        var kept = localStorage.getItem("ghostwire64/" + name);

        if (kept !== null) {
            FS.writeFile(name, Uint8Array.from(atob(kept), function (c) {
                return c.charCodeAt(0);
            }));
        }
    } catch (e) {                       /* storage off, or not ours to read */
        console.warn("No saved game: " + e);
    }
});

EM_JS(int, web_keep, (const char *path), {
    var name = UTF8ToString(path);

    try {
        localStorage.setItem("ghostwire64/" + name,
            btoa(String.fromCharCode.apply(null, FS.readFile(name))));
        return 1;
    } catch (e) {
        console.warn("Not saved: " + e);
        return 0;
    }
});

EM_JS(int, web_zoom, (int w, int h, int most), {
    var room = document.getElementById("screen");
    var fit = Math.floor(devicePixelRatio * Math.min(room.clientWidth / w,
                                                     room.clientHeight / h));

    return Math.max(1, Math.min(most, fit));
});

EM_JS(int, web_hidden, (void), {
    return document.hidden ? 1 : 0;
});

/* The page measures in its own units, which may be several pixels each. */
EM_JS(void, web_fit, (int w, int h), {
    var style = document.getElementById("canvas").style;

    style.width = w / devicePixelRatio + "px";
    style.height = h / devicePixelRatio + "px";
});

EM_JS(void, web_ready, (const char *build), {
    document.getElementById("build").textContent = UTF8ToString(build);
    document.body.classList.add("running");
});
