import QtQuick

Item {
    id: root
    property string userName: ""
    property string displayName: ""
    property string imageSource: ""
    property var view: null
    property int diameter: 40
    property color fallbackColor: "#F5DCE9"
    property color fallbackTextColor: "#B05F86"
    readonly property bool hasPicture: picture.status === Image.Ready && picture.sourceSize.width > 8
    readonly property string resolvedSource: {
        if (root.imageSource.length > 0)
            return root.imageSource
        if (root.view !== null && root.userName.length > 0)
            return "image://wmdavatar/" + root.userName + "?r=" + root.view.avatarRevision
        return ""
    }
    implicitWidth: diameter
    implicitHeight: diameter

    function initial() {
        var name = root.displayName.length > 0 ? root.displayName : root.userName
        return name.length > 0 ? name.charAt(0).toUpperCase() : "?"
    }

    function requestPicture() {
        if (root.view !== null && root.userName.length > 0)
            root.view.requestAvatar(root.userName)
    }

    onUserNameChanged: requestPicture()
    Component.onCompleted: requestPicture()

    Rectangle {
        anchors.fill: parent
        radius: width / 2
        color: root.fallbackColor
        clip: true

        Image {
            id: picture
            anchors.fill: parent
            source: root.resolvedSource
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
