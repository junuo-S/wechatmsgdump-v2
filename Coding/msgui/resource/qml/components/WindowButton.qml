import QtQuick
import "../theme"

// Frameless-window caption button (min / max / restore / close) with drawn
// glyphs, restyled to the WeChat gray caption palette.
Rectangle {
    id: windowButton
    property string kind: "close"
    property bool danger: false
    property string accessibleName: kind === "min" ? qsTr("Minimize") : kind === "max" ? qsTr("Maximize") : kind === "restore" ? qsTr("Restore") : qsTr("Close")
    signal clicked()
    width: 40
    height: 32
    radius: Theme.radiusSmall
    color: area.containsMouse ? (windowButton.danger ? Theme.danger : Theme.hoverOverlayRail) : "transparent"
    readonly property color strokeColor: windowButton.danger && area.containsMouse ? "#FFFFFF" : Theme.iconRegular

    Item {
        anchors.centerIn: parent
        width: 12
        height: 12

        Rectangle {
            visible: windowButton.kind === "min"
            anchors.centerIn: parent
            width: 10
            height: 1.4
            color: windowButton.strokeColor
        }

        Rectangle {
            visible: windowButton.kind === "max"
            anchors.centerIn: parent
            width: 10
            height: 10
            radius: 2
            color: "transparent"
            border.color: windowButton.strokeColor
            border.width: 1.4
        }

        Rectangle {
            visible: windowButton.kind === "restore"
            x: 1
            y: 3
            width: 8
            height: 7
            radius: 1
            color: "transparent"
            border.color: windowButton.strokeColor
            border.width: 1.2
        }

        Rectangle {
            visible: windowButton.kind === "restore"
            x: 4
            y: 1
            width: 8
            height: 7
            radius: 1
            color: "transparent"
            border.color: windowButton.strokeColor
            border.width: 1.2
        }

        Rectangle {
            visible: windowButton.kind === "close"
            anchors.centerIn: parent
            width: 12
            height: 1.4
            color: windowButton.strokeColor
            rotation: 45
        }

        Rectangle {
            visible: windowButton.kind === "close"
            anchors.centerIn: parent
            width: 12
            height: 1.4
            color: windowButton.strokeColor
            rotation: -45
        }
    }

    ClickArea {
        id: area
        accessibleName: windowButton.accessibleName
        focusRingColor: windowButton.danger ? Theme.textOnAccent : Theme.accent
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: windowButton.clicked()
    }
}
