import QtQuick
import QtQuick.Layouts
import "../theme"

// Left WeChat rail: the signed-in account avatar above the conversation /
// contact mode switches, plus a back action. Only modes that exist in the app
// are offered (no favorites / settings stubs).
Rectangle {
    id: rail
    property var view: null
    property string mode: "conversations"
    property real cornerRadius: 0
    signal conversationsRequested()
    signal contactsRequested()
    signal analyticsRequested()
    signal backRequested()
    signal selfInfoRequested(var anchor)

    color: Theme.railBackground
    radius: rail.cornerRadius

    // Square off the interior (right) corners; the left ones are window corners.
    Rectangle {
        anchors.right: parent.right
        width: rail.cornerRadius
        height: parent.height
        color: Theme.railBackground
        visible: rail.cornerRadius > 0
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.topMargin: Theme.titleBarHeight + 16
        anchors.bottomMargin: 12
        spacing: 12

        // Signed-in account avatar, mirroring the reference client.
        Avatar {
            id: selfAvatar
            Layout.alignment: Qt.AlignHCenter
            diameter: 40
            userName: rail.view !== null ? rail.view.selfTalker : ""
            displayName: rail.view !== null ? rail.view.selfName : ""
            clickable: rail.view !== null && rail.view.selfTalker.length > 0
            view: rail.view
            onClicked: rail.selfInfoRequested(selfAvatar)
        }

        IconButton {
            accessibleName: qsTr("Chats")
            Layout.alignment: Qt.AlignHCenter
            boxSize: 40
            iconSize: 26
            hoverColor: Theme.hoverOverlayRail
            source: rail.mode === "conversations" ? "qrc:/icons/ic_chat_green.svg" : "qrc:/icons/ic_chat_gray.svg"
            onClicked: rail.conversationsRequested()
        }

        IconButton {
            accessibleName: qsTr("Contacts")
            Layout.alignment: Qt.AlignHCenter
            boxSize: 40
            iconSize: 26
            hoverColor: Theme.hoverOverlayRail
            source: rail.mode === "contacts" ? "qrc:/icons/ic_contacts_green.svg" : "qrc:/icons/ic_contacts_gray.svg"
            onClicked: rail.contactsRequested()
        }

        // Chat statistics for the selected conversation or the whole database.
        IconButton {
            accessibleName: qsTr("Chat analytics")
            Layout.alignment: Qt.AlignHCenter
            boxSize: 40
            iconSize: 26
            hoverColor: Theme.hoverOverlayRail
            source: rail.mode === "analytics" ? "qrc:/icons/ic_analytics_green.svg" : "qrc:/icons/ic_analytics_gray.svg"
            onClicked: rail.analyticsRequested()
        }

        Item { Layout.fillHeight: true }

        Rectangle {
            Layout.alignment: Qt.AlignHCenter
            width: 40
            height: 40
            radius: Theme.radiusSmall
            color: backArea.containsMouse ? Theme.hoverOverlayRail : "transparent"

            Canvas {
                anchors.centerIn: parent
                width: 12
                height: 12
                onPaint: {
                    var ctx = getContext("2d")
                    ctx.reset()
                    ctx.strokeStyle = Theme.iconRail
                    ctx.lineWidth = 1.6
                    ctx.lineCap = "round"
                    ctx.lineJoin = "round"
                    ctx.beginPath()
                    ctx.moveTo(8, 1)
                    ctx.lineTo(3, 6)
                    ctx.lineTo(8, 11)
                    ctx.stroke()
                }
            }

            ClickArea {
                id: backArea
                accessibleName: qsTr("Back")
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: rail.backRequested()
            }
        }
    }
}
