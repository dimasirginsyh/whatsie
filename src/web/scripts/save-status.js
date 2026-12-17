// name:     save-status
// purpose:  add a floating "Save" button when viewing a WhatsApp Status (photo or
//           video) or media viewer overlay, supporting both direct blob:/data:
//           URLs and MediaSource (MSE) streams.
// depends:  standard DOM, Fetch, Canvas, and MediaSource APIs; no obfuscated
//           class names or localised strings.
// on-fail:  no-op; button stays hidden and errors are reported to bridge.
(function () {
    'use strict';
    var api = window.__whatsie || {};
    var BTN_ID = 'whatsie-save-status-btn';
    var MAX_TRACKED_MS = 16;

    // Track MediaSource buffers from DocumentCreation so MSE-backed <video>
    // statuses can still be saved when fetch(blobUrl) is rejected by Chromium.
    var mseByUrl = new Map();
    var buffersByMs = new WeakMap();
    var metaBySb = new WeakMap();

    function trimMseCache() {
        while (mseByUrl.size > MAX_TRACKED_MS) {
            var oldestKey = mseByUrl.keys().next().value;
            mseByUrl.delete(oldestKey);
        }
    }

    function hookMediaSource() {
        if (typeof window.MediaSource === 'undefined' || !window.SourceBuffer) {
            return;
        }
        var origAddSb = MediaSource.prototype.addSourceBuffer;
        MediaSource.prototype.addSourceBuffer = function (mimeType) {
            var sb = origAddSb.apply(this, arguments);
            var list = buffersByMs.get(this);
            if (!list) {
                list = [];
                buffersByMs.set(this, list);
            }
            var entry = { mime: mimeType || 'video/mp4', chunks: [] };
            list.push(entry);
            metaBySb.set(sb, entry);
            return sb;
        };

        var origAppend = SourceBuffer.prototype.appendBuffer;
        SourceBuffer.prototype.appendBuffer = function (data) {
            try {
                var entry = metaBySb.get(this);
                if (entry && data) {
                    var view = data instanceof ArrayBuffer
                        ? new Uint8Array(data)
                        : new Uint8Array(data.buffer, data.byteOffset, data.byteLength);
                    entry.chunks.push(view.slice());
                }
            } catch (_) {
                // Never break media playback if capture fails.
            }
            return origAppend.apply(this, arguments);
        };

        var origCreateUrl = URL.createObjectURL;
        URL.createObjectURL = function (obj) {
            var url = origCreateUrl.apply(this, arguments);
            try {
                if (obj && typeof MediaSource !== 'undefined' && obj instanceof MediaSource) {
                    mseByUrl.set(url, obj);
                    trimMseCache();
                }
            } catch (_) {}
            return url;
        };
    }

    try {
        hookMediaSource();
    } catch (e) {
        api.report && api.report('save-status:hook', e);
    }

    var VIEWER_SELECTORS = [
        '[data-animate-media-viewer]',
        '[data-animate-modal-popup]',
        '[data-animate-modal-backdrop]',
        '[data-testid="media-viewer-modal"]',
        '[role="dialog"][aria-modal="true"]'
    ].join(',');

    function isVisibleLarge(el) {
        if (!el) { return false; }
        var r = el.getBoundingClientRect();
        return r.width >= 160 && r.height >= 160 && r.bottom > 0 && r.right > 0;
    }

    function findActiveStatusMedia() {
        var containers = document.querySelectorAll(VIEWER_SELECTORS);
        var bestVideo = null;
        var bestVideoArea = 0;
        var bestImg = null;
        var bestImgArea = 0;

        for (var i = 0; i < containers.length; i++) {
            var root = containers[i];
            var videos = root.querySelectorAll('video');
            for (var v = 0; v < videos.length; v++) {
                var vid = videos[v];
                if (!isVisibleLarge(vid)) { continue; }
                var vr = vid.getBoundingClientRect();
                var vArea = vr.width * vr.height;
                if (vArea > bestVideoArea && (vid.currentSrc || vid.src)) {
                    bestVideo = vid;
                    bestVideoArea = vArea;
                }
            }
            var imgs = root.querySelectorAll('img');
            for (var m = 0; m < imgs.length; m++) {
                var img = imgs[m];
                if (!isVisibleLarge(img)) { continue; }
                var src = img.currentSrc || img.src || '';
                if (!src || (src.indexOf('blob:') !== 0 && src.indexOf('data:') !== 0 && src.indexOf('http') !== 0)) {
                    continue;
                }
                var ir = img.getBoundingClientRect();
                var iArea = ir.width * ir.height;
                if (iArea > bestImgArea) {
                    bestImg = img;
                    bestImgArea = iArea;
                }
            }
        }
        return bestVideo || bestImg;
    }

    function extFromMime(mime, fallback) {
        if (!mime) { return fallback; }
        var m = mime.toLowerCase();
        if (m.indexOf('mp4') !== -1) { return 'mp4'; }
        if (m.indexOf('webm') !== -1) { return 'webm'; }
        if (m.indexOf('png') !== -1) { return 'png'; }
        if (m.indexOf('webp') !== -1) { return 'webp'; }
        if (m.indexOf('gif') !== -1) { return 'gif'; }
        if (m.indexOf('jpeg') !== -1 || m.indexOf('jpg') !== -1) { return 'jpg'; }
        return fallback;
    }

    function triggerDownload(blob, ext) {
        var now = new Date();
        var pad = function (n) { return n < 10 ? '0' + n : '' + n; };
        var stamp = now.getFullYear() + pad(now.getMonth() + 1) + pad(now.getDate())
            + '-' + pad(now.getHours()) + pad(now.getMinutes()) + pad(now.getSeconds());
        var url = URL.createObjectURL(blob);
        var a = document.createElement('a');
        a.href = url;
        a.download = 'whatsapp-status-' + stamp + '.' + ext;
        a.style.display = 'none';
        document.body.appendChild(a);
        a.click();
        setTimeout(function () {
            a.remove();
            URL.revokeObjectURL(url);
        }, 4000);
    }

    function saveMediaElement(el) {
        var src = el.currentSrc || el.src || '';
        var isVideo = el.tagName === 'VIDEO';
        var fallbackExt = isVideo ? 'mp4' : 'jpg';

        return fetch(src)
            .then(function (res) {
                if (!res.ok) { throw new Error('HTTP ' + res.status); }
                return res.blob();
            })
            .then(function (blob) {
                if (!blob || blob.size === 0) { throw new Error('empty blob'); }
                triggerDownload(blob, extFromMime(blob.type, fallbackExt));
            })
            .catch(function () {
                if (isVideo && mseByUrl.has(src)) {
                    var ms = mseByUrl.get(src);
                    var buffers = buffersByMs.get(ms) || [];
                    var target = null;
                    for (var i = 0; i < buffers.length; i++) {
                        if (buffers[i].chunks.length > 0 &&
                            (!target || buffers[i].mime.indexOf('video') !== -1)) {
                            target = buffers[i];
                            if (buffers[i].mime.indexOf('video') !== -1) { break; }
                        }
                    }
                    if (target && target.chunks.length > 0) {
                        var mime = target.mime.split(';')[0] || 'video/mp4';
                        var blob = new Blob(target.chunks, { type: mime });
                        triggerDownload(blob, extFromMime(mime, 'mp4'));
                        return;
                    }
                }
                if (!isVideo && el.naturalWidth > 0 && el.naturalHeight > 0) {
                    return new Promise(function (resolve, reject) {
                        var canvas = document.createElement('canvas');
                        canvas.width = el.naturalWidth;
                        canvas.height = el.naturalHeight;
                        var ctx = canvas.getContext('2d');
                        ctx.drawImage(el, 0, 0);
                        canvas.toBlob(function (blob) {
                            if (!blob) { reject(new Error('canvas toBlob failed')); return; }
                            triggerDownload(blob, 'png');
                            resolve();
                        }, 'image/png');
                    });
                }
                throw new Error('Could not extract media data');
            });
    }

    function ensureButton() {
        var existing = document.getElementById(BTN_ID);
        if (existing) { return existing; }

        var btn = document.createElement('button');
        btn.id = BTN_ID;
        btn.type = 'button';
        btn.title = 'Save Status';
        btn.innerHTML =
            '<svg width="16" height="16" viewBox="0 0 24 24" fill="none" stroke="currentColor" ' +
            'stroke-width="2.2" stroke-linecap="round" stroke-linejoin="round" style="flex-shrink:0">' +
            '<path d="M21 15v4a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2v-4"/>' +
            '<polyline points="7 10 12 15 17 10"/><line x1="12" y1="15" x2="12" y2="3"/></svg>' +
            '<span>Save Status</span>';
        btn.style.cssText = [
            'position:fixed',
            'top:72px',
            'right:24px',
            'z-index:2147483647',
            'display:none',
            'align-items:center',
            'gap:6px',
            'padding:8px 14px',
            'border-radius:999px',
            'border:1px solid rgba(255,255,255,0.2)',
            'background:rgba(0,168,132,0.92)',
            'color:#ffffff',
            'font-family:system-ui,-apple-system,sans-serif',
            'font-size:13px',
            'font-weight:600',
            'cursor:pointer',
            'box-shadow:0 4px 14px rgba(0,0,0,0.35)'
        ].join(';');

        btn.addEventListener('click', function (ev) {
            ev.stopPropagation();
            var media = findActiveStatusMedia();
            if (!media) { return; }
            var label = btn.querySelector('span');
            if (label) { label.textContent = 'Saving...'; }
            saveMediaElement(media)
                .then(function () {
                    if (label) { label.textContent = 'Saved!'; }
                    setTimeout(function () { if (label) { label.textContent = 'Save Status'; } }, 1800);
                })
                .catch(function (err) {
                    api.report && api.report('save-status:save', err);
                    if (label) { label.textContent = 'Failed'; }
                    setTimeout(function () { if (label) { label.textContent = 'Save Status'; } }, 2000);
                });
        });

        (document.body || document.documentElement).appendChild(btn);
        return btn;
    }

    function updateButtonVisibility() {
        try {
            if (!document.body) { return; }
            var btn = ensureButton();
            var media = findActiveStatusMedia();
            btn.style.display = media ? 'inline-flex' : 'none';
        } catch (e) {
            api.report && api.report('save-status:tick', e);
        }
    }

    function start() {
        updateButtonVisibility();
        setInterval(updateButtonVisibility, 400);
    }

    if (document.readyState === 'loading') {
        document.addEventListener('DOMContentLoaded', start, { once: true });
    } else {
        start();
    }
})();
