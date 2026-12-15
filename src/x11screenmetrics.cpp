// SPDX-FileCopyrightText: 2026 deepin-topbar contributors
// SPDX-License-Identifier: MIT

#include "x11screenmetrics.h"

#include <QByteArray>
#include <QRect>
#include <QString>
#include <QtMath>

#include <X11/Xlib.h>
#include <X11/extensions/Xrandr.h>

#include <algorithm>

namespace {

QRect queryOutputGeometry(const QByteArray &outputName)
{
    if (outputName.isEmpty())
        return {};

    Display *display = XOpenDisplay(nullptr);
    if (!display)
        return {};

    int eventBase = 0;
    int errorBase = 0;
    QRect result;
    if (XRRQueryExtension(display, &eventBase, &errorBase)) {
        Window root = DefaultRootWindow(display);
        XRRScreenResources *resources = XRRGetScreenResourcesCurrent(display, root);
        if (resources) {
            for (int i = 0; i < resources->noutput; ++i) {
                XRROutputInfo *output = XRRGetOutputInfo(display, resources,
                                                         resources->outputs[i]);
                if (!output)
                    continue;

                const QByteArray name(output->name, output->nameLen);
                const bool matches = name == outputName && output->crtc != None;
                if (matches) {
                    XRRCrtcInfo *crtc = XRRGetCrtcInfo(display, resources,
                                                       output->crtc);
                    if (crtc) {
                        if (crtc->width > 0 && crtc->height > 0)
                            result = QRect(crtc->x, crtc->y, crtc->width, crtc->height);
                        XRRFreeCrtcInfo(crtc);
                    }
                }
                XRRFreeOutputInfo(output);
                if (matches)
                    break;
            }
            XRRFreeScreenResources(resources);
        }
    }

    XCloseDisplay(display);
    return result;
}

} // namespace

int X11ScreenMetrics::physicalWidth(const QByteArray &outputName)
{
    return queryOutputGeometry(outputName).width();
}

int X11ScreenMetrics::logicalOverscan(const QString &outputName,
                                      int logicalWidth,
                                      qreal dpr)
{
    if (logicalWidth <= 0 || dpr <= 0.0)
        return 0;

    int nativeWidth = physicalWidth(outputName.toLatin1());
    if (nativeWidth <= 0) {
        // Keep the fallback conservative: over-covering by at most one logical
        // pixel is preferable to leaving an uncovered strip on a fractional scale.
        nativeWidth = qCeil(logicalWidth * dpr);
    }
    return logicalOverscanForMetrics(nativeWidth, logicalWidth, dpr);
}

int X11ScreenMetrics::logicalOverscanForMetrics(int physicalWidth,
                                                int logicalWidth,
                                                qreal dpr)
{
    if (physicalWidth <= 0 || logicalWidth <= 0 || dpr <= 0.0)
        return 0;

    // Qt scales QWindow sizes with qRound(), while QXcbWindow publishes a
    // native resize increment of qRound(dpr) when high-DPI scaling is active.
    // The window manager then rounds the resulting size down to that increment.
    // For example at 1.75x: 1755 * 1.75 -> 3071 -> 3070, leaving two physical
    // pixels uncovered on a 3072 px panel. Pick the smallest logical extension
    // that maps to at least the monitor's real physical width.
    const int increment = std::max(1, qRound(dpr));
    const int maximumExtension = 4;
    for (int extension = 0; extension <= maximumExtension; ++extension) {
        const int requestedNativeWidth = qRound((logicalWidth + extension) * dpr);
        const int effectiveNativeWidth =
            (requestedNativeWidth / increment) * increment;
        if (effectiveNativeWidth >= physicalWidth)
            return extension;
    }
    return maximumExtension;
}
