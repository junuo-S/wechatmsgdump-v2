import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "."
import "../theme"

Item {
    id: root
    property var message: ({})
    property var view: null
    property bool showDay: false
    property int maxBubbleWidth: 520
    property int avatarRevision: 0
    property bool highlighted: false

    signal personRequested(string userName, string fallbackName, var anchor)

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

        Item {
            visible: root.showDay
            width: parent.width
            height: 26

            Text {
                anchors.centerIn: parent
                text: root.message.dayText !== undefined ? root.message.dayText : ""
                color: Theme.textSecondary
                font.pixelSize: 11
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
                textFormat: Text.PlainText
                color: Theme.textSecondary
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
                id: senderAvatar
                diameter: 38
                userName: root.message.senderUserName !== undefined ? root.message.senderUserName : ""
                displayName: root.message.senderName !== undefined ? root.message.senderName : ""
                imageSource: root.avatarSource()
                view: root.view
                anchors.top: parent.top
                clickable: hasText(root.message.senderUserName)
                onClicked: root.personRequested(senderAvatar.userName, senderAvatar.displayName, senderAvatar)
            }

            Column {
                id: bubbleColumn
                spacing: 4
                width: bubbleBox.width

                Text {
                    visible: root.isGroup && !root.isSelf && hasText(root.message.senderName)
                    width: bubbleBox.width
                    text: hasText(root.message.senderName) ? root.message.senderName : ""
                    textFormat: Text.PlainText
                    color: Theme.textSecondary
                    font.pixelSize: 11
                    elide: Text.ElideRight
                }

                Rectangle {
                    id: bubbleBox
                    width: root.contentWidth + 24
                    height: bubbleContent.implicitHeight + 18
                    radius: Theme.radiusBubble
                    color: root.isPlaceholder ? Theme.bubblePlaceholder : (root.isSelf ? Theme.bubbleSelf : Theme.bubbleOther)
                    border.color: Theme.accent
                    border.width: root.highlighted ? 2 : 0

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
                            color: root.isPlaceholder ? Theme.textSecondary : Theme.textPrimary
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
                            selectionColor: Theme.accent
                            selectedTextColor: Theme.textOnAccent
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
                            radius: Theme.radiusSmall
                            color: root.isSelf ? Theme.quoteSelf : Theme.quoteOther

                            Rectangle {
                                width: 3
                                radius: 1.5
                                color: root.isSelf ? "#7FD455" : "#C6C6CA"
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
                                    textFormat: Text.PlainText
                                    width: parent.width
                                    color: Theme.textSecondary
                                    font.pixelSize: 11
                                    font.weight: Font.DemiBold
                                    elide: Text.ElideRight
                                    maximumLineCount: 1
                                    visible: text.length > 0
                                }

                                Text {
                                    text: root.content.quoteText
                                    textFormat: Text.PlainText
                                    width: parent.width
                                    color: Theme.textRegular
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
                            textFormat: Text.PlainText
                            color: Theme.textSecondary
                            font.pixelSize: 12
                            wrapMode: Text.Wrap
                            maximumLineCount: 3
                            elide: Text.ElideRight
                        }

                        Text {
                            width: root.contentWidth
                            text: root.metaText()
                            color: Theme.textSecondary
                            font.pixelSize: 11
                            wrapMode: Text.Wrap
                            visible: text.length > 0
                        }
                    }

                    ClickArea {
                        anchors.fill: parent
                        acceptedButtons: Qt.RightButton
                        cursorShape: Qt.IBeamCursor
                        keyboardFocusable: false
                        accessibleRole: Accessible.NoRole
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
                    color: Theme.textSecondary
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
            radius: Theme.radiusMedium
            color: Theme.cardBackground
            border.color: Theme.inputBorder
        }

        MenuItem {
            id: copySelectionItem
            text: qsTr("Copy Selection")
            enabled: bodyEdit.selectedText.length > 0
            implicitHeight: 30
            contentItem: Text {
                text: copySelectionItem.text
                color: copySelectionItem.enabled ? Theme.textPrimary : Theme.disabledText
                font.pixelSize: 12
                leftPadding: 8
            }
            background: Rectangle {
                radius: Theme.radiusSmall
                color: copySelectionItem.highlighted ? Theme.listBackground : "transparent"
            }
            onTriggered: bodyEdit.copy()
        }

        MenuItem {
            id: copyMessageItem
            text: qsTr("Copy Message")
            implicitHeight: 30
            contentItem: Text {
                text: copyMessageItem.text
                color: copyMessageItem.enabled ? Theme.textPrimary : Theme.disabledText
                font.pixelSize: 12
                leftPadding: 8
            }
            background: Rectangle {
                radius: Theme.radiusSmall
                color: copyMessageItem.highlighted ? Theme.listBackground : "transparent"
            }
            onTriggered: root.copyMessage()
        }

        MenuItem {
            id: selectAllItem
            text: qsTr("Select All")
            implicitHeight: 30
            contentItem: Text {
                text: selectAllItem.text
                color: selectAllItem.enabled ? Theme.textPrimary : Theme.disabledText
                font.pixelSize: 12
                leftPadding: 8
            }
            background: Rectangle {
                radius: Theme.radiusSmall
                color: selectAllItem.highlighted ? Theme.listBackground : "transparent"
            }
            onTriggered: bodyEdit.selectAll()
        }
    }

    TextEdit {
        id: clipboard
        visible: false
    }
}
