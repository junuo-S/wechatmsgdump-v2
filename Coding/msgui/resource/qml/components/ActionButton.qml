import QtQuick
import "../theme"

// WeChat-style rectangular action button (primary green / secondary outlined).
// Replaces the old gradient PillButton; disabled state matches the reference
// "send" button (gray fill, gray label) instead of a blanket opacity drop.
Item {
    id: control
    property string label: ""
    property bool primary: true
    property int fontSize: 13
    signal clicked()

    implicitWidth: 96
    implicitHeight: 32

    Rectangle {
        anchors.fill: parent
        radius: Theme.radiusButton
        antialiasing: true
        color: {
            if (!control.enabled)
                return Theme.disabledBackground
            if (control.primary)
                return area.pressed ? Theme.accentPressed : (area.containsMouse ? Theme.accentHover : Theme.accent)
            return area.pressed ? Theme.hoverOverlay : (area.containsMouse ? Theme.listBackground : Theme.cardBackground)
        }
        border.width: control.primary || !control.enabled ? 0 : 1
        border.color: Theme.inputBorder
    }

    Text {
        anchors.centerIn: parent
        text: control.label
        font.pixelSize: control.fontSize
        color: !control.enabled ? Theme.disabledText : (control.primary ? Theme.textOnAccent : Theme.textRegular)
    }

    ClickArea {
        id: area
        accessibleName: control.label
        focusRingColor: control.primary ? Theme.textOnAccent : Theme.accent
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        enabled: control.enabled
        onClicked: control.clicked()
    }
}
