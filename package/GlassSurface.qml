import QtQuick 2.15

// A lightweight glass material layered over the compositor's real backdrop
// blur. Soft vertical/horizontal sheen and a restrained specular rim
// approximate the light-refracting edges of macOS Liquid Glass while still
// following the user's configured tint color and opacity.
Item {
    id: root

    property color tintColor: "#111318"
    property real tintOpacity: 0.82
    property bool glass: true
    property bool darkTheme: true
    property real cornerRadius: 0
    readonly property bool showRim: root.cornerRadius > 0

    readonly property real tintAlpha: Math.max(0.0, Math.min(1.0, root.tintOpacity))
    readonly property real glassStrength: Math.min(1.0,
                                                   Math.max(0.45, root.tintAlpha / 0.82))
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

    // Soft overhead light fading into the tinted glass.
    Rectangle {
        visible: root.glass
        anchors.fill: parent
        radius: root.cornerRadius
        gradient: Gradient {
            GradientStop {
                position: 0.0
                color: Qt.rgba(1, 1, 1,
                               (root.darkTheme ? 0.14 : 0.42) * root.glassStrength)
            }
            GradientStop {
                position: 0.30
                color: Qt.rgba(1, 1, 1,
                               (root.darkTheme ? 0.04 : 0.15) * root.glassStrength)
            }
            GradientStop {
                position: 0.62
                color: Qt.rgba(1, 1, 1, 0)
            }
            GradientStop {
                position: 1.0
                color: Qt.rgba(0, 0, 0,
                               (root.darkTheme ? 0.13 : 0.045) * root.glassStrength)
            }
        }
    }

    // Side lighting gives the flat surface a slight curved-glass feel.
    Rectangle {
        visible: root.glass
        anchors.fill: parent
        radius: root.cornerRadius
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop {
                position: 0.0
                color: Qt.rgba(1, 1, 1,
                               (root.darkTheme ? 0.075 : 0.28) * root.glassStrength)
            }
            GradientStop {
                position: 0.30
                color: Qt.rgba(1, 1, 1, 0.015 * root.glassStrength)
            }
            GradientStop {
                position: 0.64
                color: Qt.rgba(0, 0, 0, 0.01 * root.glassStrength)
            }
            GradientStop {
                position: 1.0
                color: Qt.rgba(0, 0, 0,
                               (root.darkTheme ? 0.065 : 0.025) * root.glassStrength)
            }
        }
    }

    // Neutral contrast layer: sits above the glass lighting so bright
    // backdrop pages cannot wash out white text at low opacity.
    Rectangle {
        visible: root.contrastScrim > 0
        anchors.fill: parent
        radius: root.cornerRadius
        color: root.scrimColor
    }

    // Crisp top-edge highlight, kept clear of the rounded corners.
    Rectangle {
        visible: root.glass && root.showRim
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.leftMargin: root.cornerRadius
        anchors.rightMargin: root.cornerRadius
        height: 1
        color: Qt.rgba(1, 1, 1,
                       (root.darkTheme ? 0.34 : 0.86) * root.glassStrength)
    }

    // Outer edge: quiet contrast line when glass is off, brighter rim when on.
    Rectangle {
        visible: root.showRim
        anchors.fill: parent
        radius: root.cornerRadius
        color: "transparent"
        border.width: 1
        border.color: root.glass
                      ? (root.darkTheme ? Qt.rgba(1, 1, 1, 0.26)
                                        : Qt.rgba(0, 0, 0, 0.12))
                      : (root.darkTheme ? Qt.rgba(1, 1, 1, 0.14)
                                        : Qt.rgba(0, 0, 0, 0.12))
    }

    // Inner specular rim: the thin second reflection that reads as glass.
    Rectangle {
        visible: root.glass && root.showRim
        anchors.fill: parent
        anchors.margins: 1
        radius: Math.max(0, root.cornerRadius - 1)
        color: "transparent"
        border.width: 1
        border.color: Qt.rgba(1, 1, 1,
                              (root.darkTheme ? 0.10 : 0.58) * root.glassStrength)
    }
}
