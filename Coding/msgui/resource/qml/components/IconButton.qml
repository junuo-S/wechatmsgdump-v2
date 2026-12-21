import QtQuick
import "../theme"

// Square hover-target icon button used by the rail, chat header and composer.
// The glyph color is baked into the SVG asset, so no runtime recolor effect is
// needed (keeps rendering cheap and dependency-free).
Rectangle {
    id: control
    property url source: ""
    property int iconSize: 20
    property int boxSize: 32
    property color hoverColor: Theme.hoverOverlay
    property bool hoverBackground: true
    property string accessibleName: ""
    signal clicked()

    width: boxSize
    height: boxSize
    radius: Theme.radiusSmall
    color: area.containsMouse && control.hoverBackground ? control.hoverColor : "transparent"

    Image {
        anchors.centerIn: parent
        width: control.iconSize
        height: control.iconSize
        source: control.source
        fillMode: Image.PreserveAspectFit
        sourceSize.width: control.iconSize * 2
        sourceSize.height: control.iconSize * 2
    }

    ClickArea {
        id: area
        accessibleName: control.accessibleName
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: control.clicked()
    }
}
