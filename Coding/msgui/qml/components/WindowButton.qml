import QtQuick

Rectangle {
    id: windowButton
    property string kind: "close"
    property bool danger: false
    signal clicked()
    width: 32
    height: 32
    radius: 8
    color: area.containsMouse ? (windowButton.danger ? "#E05A7A" : "#F3E6F0") : "transparent"
    readonly property color strokeColor: windowButton.danger && area.containsMouse ? "#FFFFFF" : "#8B7A95"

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

    MouseArea {
        id: area
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: windowButton.clicked()
    }
}
