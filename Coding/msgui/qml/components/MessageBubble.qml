import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "."

Item {
    id: root
    property var message: ({})
    property var view: null
    property bool showDay: false
    property int maxBubbleWidth: 520
    property int avatarRevision: 0
    property bool highlighted: false

    readonly property var content: message.content !== undefined ? message.content : ({})
    readonly property bool isSelf: message.isSelf === true
    readonly property bool isSystem: message.type === 17 || message.type === 18 || message.type === 19
    readonly property bool isGroup: message.isGroup === true
    readonly property bool isPlaceholder: root.content.placeholder === true

    implicitHeight: contentColumn.implicitHeight + 14

    TextMetrics {
        id: bodyMetrics
        font.pixelSize: 14
        font.italic: root.isPlaceholder
        text: root.bodyText()
    }

    TextMetrics {
        id: descriptionMetrics
        font.pixelSize: 12
        text: hasText(root.content.description) ? root.content.description : ""
    }

    TextMetrics {
        id: metaMetrics
        font.pixelSize: 11
        text: root.metaText()
    }

    TextMetrics {
        id: quoteSenderMetrics
        font.pixelSize: 11
        font.weight: Font.DemiBold
        text: hasText(root.content.quoteSender) ? root.content.quoteSender : ""
    }

    TextMetrics {
        id: quoteTextMetrics
        font.pixelSize: 12
        text: hasText(root.content.quoteText) ? root.content.quoteText.replace(/\r?\n/g, " ") : ""
    }

    readonly property int maxContentWidth: root.maxBubbleWidth - 24

    // The quote card is a block of its own: give it enough width for its longest
    // line (capped by the bubble limit) so a short reply is not squeezed into a
    // one-character column.
    readonly property int quoteWidth: {
        if (!hasText(root.content.quoteText))
            return 0
        var natural = Math.max(Math.min(quoteSenderMetrics.advanceWidth, 220), quoteTextMetrics.advanceWidth)
        return Math.min(root.maxContentWidth, Math.max(148, natural + 36))
    }

    readonly property int contentWidth: Math.min(root.maxContentWidth, Math.max(20, Math.max(bodyMetrics.advanceWidth, Math.max(descriptionMetrics.advanceWidth, metaMetrics.advanceWidth)) + 2, root.quoteWidth))

    function hasText(value) {
        return value !== undefined && value !== null && value.length > 0
    }

    function bodyText() {
        var c = root.content
        if (root.message.type === 1)
            return hasText(c.text) ? c.text : ""
        if (hasText(c.unavailableReason))
            return c.unavailableReason
        if (hasText(c.text))
            return c.text
        if (hasText(c.title))
            return c.title
        if (hasText(c.amount))
            return c.amount
        return ""
    }

    function metaText() {
        var c = root.content
        var parts = []
        if (hasText(c.fileName))
            parts.push(c.fileName)
        if (c.fileSize > 0)
            parts.push(formatSize(c.fileSize))
        if (c.durationMs > 0)
            parts.push(Math.round(c.durationMs / 1000) + "″")
        if (hasText(c.sourceName))
            parts.push(c.sourceName)
        if (hasText(c.label) && !hasText(c.title) && !hasText(c.text))
            parts.push(c.label)
        return parts.join("  ·  ")
    }

    function formatSize(bytes) {
        if (bytes >= 1048576)
            return (bytes / 1048576).toFixed(1) + " MB"
        if (bytes >= 1024)
            return Math.round(bytes / 1024) + " KB"
        return bytes + " B"
    }

    function avatarSource() {
        if (!hasText(root.message.senderUserName))
            return ""
        return "image://wmdavatar/" + root.message.senderUserName + "?r=" + root.avatarRevision
    }

    function messageTextForCopy() {
        var parts = []
        var body = root.bodyText()
        if (hasText(body))
            parts.push(body)
        if (hasText(root.content.quoteText)) {
            var quote = hasText(root.content.quoteSender)
                    ? root.content.quoteSender + "：" + root.content.quoteText
                    : root.content.quoteText
            parts.push("「" + quote + "」")
        }
        if (hasText(root.content.description) && root.content.description !== body)
            parts.push(root.content.description)
        var meta = root.metaText()
        if (hasText(meta))
            parts.push(meta)
        return parts.join("\n")
    }

    function copyMessage() {
        var value = root.messageTextForCopy()
        if (!hasText(value))
            return
        clipboard.text = value
        clipboard.selectAll()
        clipboard.copy()
    }

    Component.onCompleted: {
        if (root.view && hasText(root.message.senderUserName))
            root.view.requestAvatar(root.message.senderUserName)
    }

    Column {
        id: contentColumn
        width: root.width
        spacing: 8

        Rectangle {
            visible: root.showDay
            width: parent.width
            height: 26
            color: "transparent"

            Rectangle {
                anchors.centerIn: parent
                width: dayLabel.implicitWidth + 20
                height: 22
                radius: 11
                color: "#F1EAF5"

                Text {
                    id: dayLabel
                    anchors.centerIn: parent
                    text: root.message.dayText !== undefined ? root.message.dayText : ""
                    color: "#9C8AA5"
                    font.pixelSize: 11
                }
            }
        }

        Row {
            visible: root.isSystem
            width: parent.width
            topPadding: 4
            bottomPadding: 4

            Text {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                text: root.bodyText()
                color: "#A593AE"
                font.pixelSize: 12
                wrapMode: Text.Wrap
            }
        }

        Row {
            id: messageRow
            visible: !root.isSystem
            width: parent.width
            spacing: 10
            layoutDirection: root.isSelf ? Qt.RightToLeft : Qt.LeftToRight

            Avatar {
                diameter: 34
                userName: root.message.senderUserName !== undefined ? root.message.senderUserName : ""
                displayName: root.message.senderName !== undefined ? root.message.senderName : ""
                imageSource: root.avatarSource()
                view: root.view
                anchors.top: parent.top
            }

            Column {
                id: bubbleColumn
                spacing: 4
                width: bubbleBox.width

                Text {
                    visible: root.isGroup && !root.isSelf && hasText(root.message.senderName)
                    width: bubbleBox.width
                    text: hasText(root.message.senderName) ? root.message.senderName : ""
                    color: "#A593AE"
                    font.pixelSize: 11
                    elide: Text.ElideRight
                }

                Rectangle {
                    id: bubbleBox
                    width: root.contentWidth + 24
                    height: bubbleContent.implicitHeight + 18
                    radius: 14
                    color: root.isPlaceholder ? "#F8F4FA" : (root.isSelf ? "#FFE4EF" : "#FFFFFF")
                    border.color: root.isPlaceholder ? "#DCCBE8" : (root.isSelf ? "#F7C3D8" : "#F0E2EA")
                    border.width: root.highlighted ? 2 : 1

                    Column {
                        id: bubbleContent
                        x: 12
                        y: 9
                        width: root.contentWidth
                        spacing: 5

                        TextEdit {
                            id: bodyEdit
                            width: root.contentWidth
                            height: text.length > 0 ? contentHeight : 0
                            text: root.bodyText()
                            color: root.isPlaceholder ? "#8B7A95" : "#4B3B57"
                            font.pixelSize: 14
                            font.italic: root.isPlaceholder
                            wrapMode: TextEdit.Wrap
                            textFormat: TextEdit.PlainText
                            visible: text.length > 0
                            readOnly: true
                            selectByMouse: true
                            persistentSelection: true
                            activeFocusOnPress: true
                            cursorVisible: false
                            selectionColor: "#F7C3D8"
                            selectedTextColor: "#4B3B57"
                            leftPadding: 0
                            rightPadding: 0
                            topPadding: 0
                            bottomPadding: 0
                        }

                        Rectangle {
                            id: quoteCard
                            visible: hasText(root.content.quoteText)
                            width: parent.width
                            height: Math.max(quoteColumn.implicitHeight + 16, 38)
                            radius: 10
                            color: root.isSelf ? "#FFF8FC" : "#F9F4FB"
                            border.width: 1
                            border.color: root.isSelf ? "#F8D6E6" : "#EEE2F4"

                            Rectangle {
                                width: 3
                                radius: 1.5
                                color: root.isSelf ? "#E78CB3" : "#B79BD3"
                                anchors.left: parent.left
                                anchors.top: parent.top
                                anchors.bottom: parent.bottom
                                anchors.topMargin: 8
                                anchors.bottomMargin: 8
                            }

                            Column {
                                id: quoteColumn
                                x: 14
                                y: 8
                                width: parent.width - 26
                                spacing: 3

                                Text {
                                    text: hasText(root.content.quoteSender) ? root.content.quoteSender : ""
                                    width: parent.width
                                    color: root.isSelf ? "#B25E86" : "#8F6BA5"
                                    font.pixelSize: 11
                                    font.weight: Font.DemiBold
                                    elide: Text.ElideRight
                                    maximumLineCount: 1
                                    visible: text.length > 0
                                }

                                Text {
                                    text: root.content.quoteText
                                    width: parent.width
                                    color: "#6E5879"
                                    font.pixelSize: 12
                                    lineHeight: 1.3
                                    lineHeightMode: Text.ProportionalHeight
                                    wrapMode: Text.WrapAtWordBoundaryOrAnywhere
                                    maximumLineCount: 3
                                    elide: Text.ElideRight
                                }
                            }
                        }

                        Text {
                            visible: hasText(root.content.description) && root.content.description !== root.bodyText()
                            width: root.contentWidth
                            text: root.content.description
                            color: "#8B7A95"
                            font.pixelSize: 12
                            wrapMode: Text.Wrap
                            maximumLineCount: 3
                            elide: Text.ElideRight
                        }

                        Text {
                            width: root.contentWidth
                            text: root.metaText()
                            color: "#A593AE"
                            font.pixelSize: 11
                            wrapMode: Text.Wrap
                            visible: text.length > 0
                        }
                    }

                    MouseArea {
                        anchors.fill: parent
                        acceptedButtons: Qt.RightButton
                        cursorShape: Qt.IBeamCursor
                        onClicked: {
                            var point = mapToItem(root, mouse.x, mouse.y)
                            textMenu.x = point.x
                            textMenu.y = point.y
                            textMenu.open()
                        }
                    }
                }

                Text {
                    width: bubbleColumn.width
                    text: root.message.timeText !== undefined ? root.message.timeText : ""
                    color: "#BDAEC6"
                    font.pixelSize: 10
                    horizontalAlignment: root.isSelf ? Text.AlignRight : Text.AlignLeft
                }
            }
        }
    }

    Menu {
        id: textMenu
        width: 140
        padding: 4
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

        background: Rectangle {
            radius: 10
            color: "#FFFFFF"
            border.color: "#EFE3ED"
        }

        MenuItem {
            id: copySelectionItem
            text: qsTr("Copy Selection")
            enabled: bodyEdit.selectedText.length > 0
            implicitHeight: 30
            contentItem: Text {
                text: copySelectionItem.text
                color: copySelectionItem.enabled ? "#4B3B57" : "#C8BBD0"
                font.pixelSize: 12
                leftPadding: 8
            }
            background: Rectangle {
                radius: 6
                color: copySelectionItem.highlighted ? "#FFF0F6" : "transparent"
            }
            onTriggered: bodyEdit.copy()
        }

        MenuItem {
            id: copyMessageItem
            text: qsTr("Copy Message")
            implicitHeight: 30
            contentItem: Text {
                text: copyMessageItem.text
                color: copyMessageItem.enabled ? "#4B3B57" : "#C8BBD0"
                font.pixelSize: 12
                leftPadding: 8
            }
            background: Rectangle {
                radius: 6
                color: copyMessageItem.highlighted ? "#FFF0F6" : "transparent"
            }
            onTriggered: root.copyMessage()
        }

        MenuItem {
            id: selectAllItem
            text: qsTr("Select All")
            implicitHeight: 30
            contentItem: Text {
                text: selectAllItem.text
                color: selectAllItem.enabled ? "#4B3B57" : "#C8BBD0"
                font.pixelSize: 12
                leftPadding: 8
            }
            background: Rectangle {
                radius: 6
                color: selectAllItem.highlighted ? "#FFF0F6" : "transparent"
            }
            onTriggered: bodyEdit.selectAll()
        }
    }

    TextEdit {
        id: clipboard
        visible: false
    }
}
