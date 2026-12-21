import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../theme"

// WeChat-style bottom composer repurposed as the chat-history search input:
// a bordered box with the editable area on top and a toolbar row underneath
// (clear + submit right). The search scope is decided by the page exactly as
// before (header icon = current chat, list Enter = all chats); the composer
// offers no scope switch because the original viewer had none. Media/emoji
// toolbar entries are intentionally absent because the viewer has no such
// features.
Rectangle {
    id: composer
    property bool searching: false
    signal submitted(string keyword)
    signal dismissed()

    function focusInput() {
        searchInput.forceActiveFocus()
    }

    function setKeyword(value) {
        searchInput.text = value
    }

    implicitHeight: 96
    color: Theme.composerBackground
    border.color: Theme.inputBorder
    border.width: 1
    radius: Theme.radiusMedium

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        TextField {
            id: searchInput
            objectName: "searchInput"
            Accessible.name: qsTr("Search chat history")
            Layout.fillWidth: true
            Layout.fillHeight: true
            placeholderText: qsTr("Search chat history")
            color: Theme.textPrimary
            font.pixelSize: 13
            selectByMouse: true
            leftPadding: 12
            rightPadding: 12
            topPadding: 10
            bottomPadding: 4
            background: Item {}
            onAccepted: composer.submitted(text)
            Keys.onEscapePressed: composer.dismissed()
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: 40
            Layout.leftMargin: 10
            Layout.rightMargin: 10
            Layout.bottomMargin: 8
            spacing: 8

            Item { Layout.fillWidth: true }

            BusyIndicator {
                visible: composer.searching
                running: composer.searching
                implicitWidth: 18
                implicitHeight: 18
            }

            IconButton {
                objectName: "searchClearButton"
                accessibleName: qsTr("Clear search text")
                visible: searchInput.text.length > 0
                boxSize: 26
                iconSize: 16
                source: "qrc:/icons/ic_close.svg"
                onClicked: searchInput.text = ""
            }

            ActionButton {
                implicitWidth: 72
                implicitHeight: 28
                fontSize: 12
                label: qsTr("Search")
                enabled: searchInput.text.length > 0
                onClicked: composer.submitted(searchInput.text)
            }
        }
    }
}
