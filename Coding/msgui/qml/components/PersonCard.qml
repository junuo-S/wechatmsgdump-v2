import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../theme"

// Generic, WeChat-style person information card.
//
// Presentation only: the caller resolves the identity through
// view.personInfo(userName, fallbackName) and owns every navigation side
// effect, so the same card serves chat avatars, member lists and the rail.
Popup {
    id: card
    property var view: null
    property var info: null
    property string categoryText: ""

    signal openConversationRequested(string talker)
    signal copyAccountRequested(string account)

    width: 300
    height: body.implicitHeight + 32
    padding: 0
    modal: false
    focus: true
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    background: null

    function field(name) {
        if (card.info === null || card.info === undefined)
            return ""
        var value = card.info[name]
        return value === undefined || value === null ? "" : value
    }

    // Only fields that carry information are listed; an unknown account (for
    // example a group member missing from the contact table) degrades to the
    // account id plus whatever the caller passed as a fallback name.
    readonly property var fieldRows: {
        var rows = []
        var nickname = card.field("nickName")
        if (nickname.length > 0 && nickname !== card.field("displayName"))
            rows.push({ label: qsTr("Nickname"), value: nickname })
        var remark = card.field("remark")
        if (remark.length > 0)
            rows.push({ label: qsTr("Remark"), value: remark })
        var alias = card.field("alias")
        if (alias.length > 0)
            rows.push({ label: qsTr("WeChat ID"), value: alias })
        if (card.field("known") === true && card.categoryText.length > 0)
            rows.push({ label: qsTr("Type"), value: card.categoryText })
        if (card.field("hasConversation") === true)
            rows.push({ label: qsTr("Messages"), value: qsTr("%1 messages · last %2").arg(card.field("messageCount")).arg(card.field("timeText")) })
        else if (card.field("known") === true)
            rows.push({ label: qsTr("Messages"), value: qsTr("No chat history") })
        return rows
    }

    //! Opens the card for \a person next to \a anchorItem (or centered).
    function openFor(person, anchorItem) {
        card.info = person
        card.open()
        Qt.callLater(function() {
            card.positionNear(anchorItem)
        })
    }

    function positionNear(anchorItem) {
        var overlay = card.parent
        if (!overlay)
            return
        var availableWidth = overlay.width !== undefined ? overlay.width : card.width
        var availableHeight = overlay.height !== undefined ? overlay.height : card.height
        var x = (availableWidth - card.width) / 2
        var y = (availableHeight - card.height) / 2
        if (anchorItem !== null && anchorItem !== undefined) {
            // Popup coordinates are relative to its parent item, so map into
            // that item instead of window coordinates.
            var topLeft = anchorItem.mapToItem(overlay, 0, 0)
            var bottomRight = anchorItem.mapToItem(overlay, anchorItem.width, anchorItem.height)
            x = (topLeft.x + bottomRight.x) / 2 - card.width / 2
            y = bottomRight.y + 8
            if (y + card.height > availableHeight - 8)
                y = topLeft.y - card.height - 8
        }
        card.x = Math.max(8, Math.min(x, availableWidth - card.width - 8))
        card.y = Math.max(8, Math.min(y, availableHeight - card.height - 8))
    }

    contentItem: Item {
        Card {
            anchors.fill: parent
        }

        ColumnLayout {
            id: body
            anchors.fill: parent
            anchors.margins: 16
            spacing: 10

            RowLayout {
                Layout.fillWidth: true
                spacing: 12

                Avatar {
                    diameter: 52
                    userName: card.field("userName")
                    displayName: card.field("displayName")
                    view: card.view
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 3

                    Text {
                        Layout.fillWidth: true
                        text: card.field("displayName")
                        color: Theme.textPrimary
                        font.pixelSize: 16
                        font.bold: true
                        elide: Text.ElideRight
                    }

                    Text {
                        Layout.fillWidth: true
                        text: card.field("userName")
                        color: Theme.textSecondary
                        font.pixelSize: 11
                        elide: Text.ElideMiddle
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 1
                color: Theme.hairline
            }

            PersonInfoFields {
                Layout.fillWidth: true
                rows: card.fieldRows
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                ActionButton {
                    objectName: "openConversationButton"
                    Layout.fillWidth: true
                    implicitHeight: 30
                    fontSize: 12
                    label: qsTr("Open Conversation")
                    visible: card.field("hasConversation") === true
                    onClicked: {
                        card.openConversationRequested(card.field("userName"))
                        card.close()
                    }
                }

                ActionButton {
                    objectName: "copyIdButton"
                    Layout.fillWidth: true
                    implicitHeight: 30
                    fontSize: 12
                    primary: false
                    label: qsTr("Copy ID")
                    visible: card.field("userName").length > 0
                    onClicked: card.copyAccountRequested(card.field("userName"))
                }
            }
        }
    }
}
