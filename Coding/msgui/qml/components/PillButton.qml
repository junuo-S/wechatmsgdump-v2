import QtQuick
import QtQuick.Controls

Item {
    id: control
    property string label: ""
    property bool primary: true
    property int fontSize: primary ? 15 : 13
    signal clicked()
    implicitWidth: 200
    implicitHeight: 46
    opacity: enabled ? 1.0 : 0.45

    Rectangle {
        anchors.fill: parent
        radius: height / 2
        antialiasing: true
        visible: control.primary
        gradient: Gradient {
            GradientStop { position: 0.0; color: area.pressed ? "#F06FA0" : (area.containsMouse ? "#FF8DB5" : "#FF9DC0") }
            GradientStop { position: 1.0; color: area.pressed ? "#8F6FE6" : (area.containsMouse ? "#A98CFF" : "#B99CFF") }
        }
    }

    Rectangle {
        anchors.fill: parent
        radius: height / 2
        antialiasing: true
        visible: !control.primary
        color: area.pressed ? "#FFE3F0" : (area.containsMouse ? "#FFF0F6" : "#FFFFFF")
        border.color: "#F3BFD6"
        border.width: 1
    }

    Text {
        anchors.centerIn: parent
        text: control.label
        color: control.primary ? "#FFFFFF" : "#D4689B"
        font.pixelSize: control.fontSize
        font.bold: control.primary
    }

    MouseArea {
        id: area
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        enabled: control.enabled
        onClicked: control.clicked()
    }
}
