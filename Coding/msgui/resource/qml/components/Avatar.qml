import QtQuick
import "../theme"

// Square-rounded WeChat avatar with lazy provider-backed picture and a neutral
// initial-letter fallback. Clicking is opt-in so avatars embedded in clickable
// rows keep forwarding their row's click instead of swallowing it.
Item {
    id: root
    property string userName: ""
    property string displayName: ""
    property string imageSource: ""
    property var view: null
    property int diameter: 40
    property bool clickable: false
    property color fallbackColor: "#C8C8C8"
    property color fallbackTextColor: "#FFFFFF"
    property string loadedSource: ""
    readonly property bool hasPicture: picture.status === Image.Ready && picture.sourceSize.width > 8
    implicitWidth: diameter
    implicitHeight: diameter
    signal clicked()

    function initial() {
        var name = root.displayName.length > 0 ? root.displayName : root.userName
        return name.length > 0 ? name.charAt(0).toUpperCase() : "?"
    }

    function requestPicture() {
        if (root.view !== null && root.userName.length > 0)
            root.view.requestAvatar(root.userName)
    }

    function refresh() {
        var url = ""
        if (root.imageSource.length > 0)
            url = root.imageSource
        else if (root.view !== null && root.userName.length > 0)
            url = "image://wmdavatar/" + root.userName + "?r=" + root.view.avatarRevision
        if (url !== root.loadedSource)
            root.loadedSource = url
    }

    onUserNameChanged: {
        root.loadedSource = ""
        root.requestPicture()
        root.refresh()
    }
    onImageSourceChanged: root.refresh()
    Component.onCompleted: {
        root.requestPicture()
        root.refresh()
    }

    Connections {
        target: root.view
        function onAvatarRevisionChanged() {
            root.refresh()
        }
    }

    Rectangle {
        anchors.fill: parent
        radius: Theme.avatarRadius
        color: root.fallbackColor
        clip: true

        Image {
            id: picture
            anchors.fill: parent
            source: root.loadedSource
            visible: root.hasPicture
            fillMode: Image.PreserveAspectCrop
            asynchronous: true
            cache: true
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

    ClickArea {
        anchors.fill: parent
        enabled: root.clickable
        hoverEnabled: root.clickable
        cursorShape: Qt.PointingHandCursor
        accessibleName: root.displayName.length > 0 ? root.displayName : root.userName
        onClicked: root.clicked()
    }
}
