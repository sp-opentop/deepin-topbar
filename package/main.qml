import QtQuick 2.15
import QtQuick.Window 2.15

// DDE Shell expects a QWindow as the plugin root object. Keep a tiny hidden
// host window and let each QScreen own a visible TopbarWindow layer surface.
// This avoids the single-window limitation of DPanel while keeping one shared
// C++/DConfig backend for every display.
Window {
    id: host

    objectName: "dde-shell-topbar-host"
    visible: false
    width: 1
    height: 1
    color: "transparent"

    QtObject {
        id: topbarCoordinator
        signal popupRequested(var source)
    }

    Instantiator {
        model: Qt.application.screens
        delegate: TopbarWindow {
            required property var modelData
            targetScreen: modelData
            popupCoordinator: topbarCoordinator
        }

        onObjectAdded: function(index, object) {
            console.info("TopbarPanel: topbar added for", object.screenName, "at index", index)
        }

        onObjectRemoved: function(index, object) {
            console.info("TopbarPanel: topbar removed for", object.screenName, "at index", index)
        }
    }
}
