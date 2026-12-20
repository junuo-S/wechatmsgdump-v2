import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../theme"

// Contact details pane shown on the right while the contacts tab is active.
// Clicking a contact never opens a chat by itself: the pane owns that step and
// exposes it as an explicit action. Presentation only; the page resolves the
// identity and handles navigation and copying.
Rectangle {
    id: profile
    property var view: null
    property var info: null
    property string categoryText: ""
    property real cornerRadius: 0

    signal openConversationRequested(string talker)
    signal copyAccountRequested(string account)
    signal closeRequested()

    color: Theme.chatBackground
    radius: profile.cornerRadius

    function field(name) {
        if (profile.info === null || profile.info === undefined)
            return ""
        var value = profile.info[name]
        return value === undefined || value === null ? "" : value
    }

    readonly property var fieldRows: {
        var rows = []
        var nickname = profile.field("nickName")
        if (nickname.length > 0 && nickname !== profile.field("displayName"))
            rows.push({ label: qsTr("Nickname"), value: nickname })
        var remark = profile.field("remark")
        if (remark.length > 0)
            rows.push({ label: qsTr("Remark"), value: remark })
        var alias = profile.field("alias")
        if (alias.length > 0)
            rows.push({ label: qsTr("WeChat ID"), value: alias })
        if (profile.field("known") === true && profile.categoryText.length > 0)
            rows.push({ label: qsTr("Type"), value: profile.categoryText })
        rows.push({ label: qsTr("Messages"), value: profile.field("hasConversation") === true
                        ? qsTr("%1 messages · last %2").arg(profile.field("messageCount")).arg(profile.field("timeText"))
                        : qsTr("No chat history") })
        return rows
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.topMargin: Theme.titleBarHeight
        spacing: 0

        // Header matches the chat header height so switching panes keeps the
        // window rhythm stable.
        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: Theme.headerHeight

            Text {
                anchors.left: parent.left
                anchors.leftMargin: 20
                anchors.verticalCenter: parent.verticalCenter
                text: qsTr("Contact Info")
                color: Theme.textPrimary
                font.pixelSize: 16
            }

            IconButton {
                objectName: "profileCloseButton"
                accessibleName: qsTr("Close contact info")
                anchors.right: parent.right
                anchors.rightMargin: 12
                anchors.verticalCenter: parent.verticalCenter
                source: "qrc:/icons/ic_close.svg"
                onClicked: profile.closeRequested()
            }
        }

        Flickable {
            Layout.fillWidth: true
            Layout.fillHeight: true
            contentHeight: contentColumn.implicitHeight + 32
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

            ColumnLayout {
                id: contentColumn
                width: Math.min(parent.width - 64, 420)
                anchors.horizontalCenter: parent.horizontalCenter
                spacing: 14

                Avatar {
                    Layout.alignment: Qt.AlignHCenter
                    Layout.topMargin: 20
                    diameter: 72
                    userName: profile.field("userName")
                    displayName: profile.field("displayName")
                    view: profile.view
                }

                Text {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    text: profile.field("displayName")
                    color: Theme.textPrimary
                    font.pixelSize: 18
                    font.bold: true
                    elide: Text.ElideRight
                }

                Text {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    text: profile.field("userName")
                    color: Theme.textSecondary
                    font.pixelSize: 11
                    elide: Text.ElideMiddle
                }

                Card {
                    Layout.fillWidth: true
                    Layout.topMargin: 6
                    Layout.preferredHeight: detailColumn.implicitHeight + 24
                    radius: Theme.radiusMedium

                    PersonInfoFields {
                        id: detailColumn
                        anchors.fill: parent
                        anchors.margins: 12
                        labelWidth: 74
                        rowSpacing: 8
                        rows: profile.fieldRows
                    }
                }

                ActionButton {
                    objectName: "profileOpenButton"
                    Layout.fillWidth: true
                    implicitHeight: 36
                    fontSize: 13
                    label: qsTr("Open Conversation")
                    enabled: profile.field("hasConversation") === true
                    onClicked: profile.openConversationRequested(profile.field("userName"))
                }

                ActionButton {
                    objectName: "profileCopyButton"
                    Layout.fillWidth: true
                    implicitHeight: 36
                    fontSize: 13
                    primary: false
                    label: qsTr("Copy ID")
                    enabled: profile.field("userName").length > 0
                    onClicked: profile.copyAccountRequested(profile.field("userName"))
                }

                Text {
                    Layout.fillWidth: true
                    Layout.bottomMargin: 16
                    horizontalAlignment: Text.AlignHCenter
                    visible: profile.field("hasConversation") !== true
                    text: qsTr("There is no conversation with this contact yet")
                    color: Theme.textSecondary
                    font.pixelSize: 11
                    wrapMode: Text.WordWrap
                }
            }
        }
    }
}
