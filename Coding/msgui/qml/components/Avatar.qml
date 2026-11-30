import QtQuick

Item {
    id: root
    property string userName: ""
    property string displayName: ""
    property string imageSource: ""
    property int diameter: 40
    property color fallbackColor: "#F5DCE9"
    property color fallbackTextColor: "#B05F86"
    readonly property bool hasPicture: picture.status === Image.Ready && picture.sourceSize.width > 8
    implicitWidth: diameter
    implicitHeight: diameter

    function initial() {
        var name = root.displayName.length > 0 ? root.displayName : root.userName
        return name.length > 0 ? name.charAt(0).toUpperCase() : "?"
    }

    Rectangle {
        anchors.fill: parent
        radius: width / 2
        color: root.fallbackColor
        clip: true

        Image {
            id: picture
            anchors.fill: parent
            source: root.imageSource
            visible: root.hasPicture
            fillMode: Image.PreserveAspectCrop
            asynchronous: true
        }

        Text {
            anchors.centerIn: parent
            visible: !root.hasPicture
            text: root.initial()
            color: root.fallbackTextColor
            font.pixelSize: Math.max(10, Math.round(root.diameter * 0.38))
            font.bold: true
        }
    }
}
