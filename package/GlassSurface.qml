import QtQuick 2.15

// Flat translucent material mirroring DDE Dock's StyledBehindWindowBlur:
// a single uniform blendColor layer over the compositor backdrop blur, plus
// a neutral readability scrim. Directional gradients and bright specular rims
// are deliberately omitted so the surface reads as flat glass like the Dock.
Item {
    id: root

    property color tintColor: "#111318"
    property real tintOpacity: 0.82
    property bool darkTheme: true
    property real cornerRadius: 0
    readonly property bool showBorder: root.cornerRadius > 0

    readonly property real tintAlpha: Math.max(0.0, Math.min(1.0, root.tintOpacity))
    // A translucent tint alone cannot keep white text readable over a bright
    // window. Enforce a neutral readability floor so the material stays dark
    // in dark themes (and light in light themes) even at minimum opacity,
    // while the backdrop blur and the user's tint hue remain visible.
    readonly property real readabilityFloor: 0.66
    readonly property real contrastScrim: {
        if (root.tintAlpha >= root.readabilityFloor)
            return 0
        const remainingBackdrop = 1 - root.readabilityFloor
        return Math.max(0, Math.min(0.70,
            1 - remainingBackdrop / Math.max(0.01, 1 - root.tintAlpha)))
    }
    readonly property color scrimColor: root.darkTheme
                                      ? Qt.rgba(0.015, 0.018, 0.025, root.contrastScrim)
                                      : Qt.rgba(1, 1, 1, root.contrastScrim)
    readonly property color baseColor: Qt.rgba(root.tintColor.r,
                                               root.tintColor.g,
                                               root.tintColor.b,
                                               root.tintAlpha)

    Rectangle {
        anchors.fill: parent
        radius: root.cornerRadius
        color: root.baseColor
    }

    // Uniform contrast layer: keeps text legible at low opacity without
    // introducing any shading or volume.
    Rectangle {
        visible: root.contrastScrim > 0
        anchors.fill: parent
        radius: root.cornerRadius
        color: root.scrimColor
    }

    // Dock-style single quiet hairline for rounded popups. No inner rim or
    // bright edge highlight, which are what previously created a beveled look.
    Rectangle {
        visible: root.showBorder
        anchors.fill: parent
        radius: root.cornerRadius
        color: "transparent"
        border.width: 1
        border.color: root.darkTheme ? Qt.rgba(0, 0, 0, 0.30)
                                     : Qt.rgba(0, 0, 0, 0.14)
    }
}
