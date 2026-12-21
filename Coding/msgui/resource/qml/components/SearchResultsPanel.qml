import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../theme"

// Overlay listing chat-history search results above the message list.
Rectangle {
    id: panel
    property var view: null
    property bool scopeAll: false
    property real cornerRadius: 0
    signal closeRequested()
    signal resultActivated(string talker, double createTime, double localId)

    color: Theme.chatBackground
    radius: panel.cornerRadius

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 8

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Text {
                Layout.fillWidth: true
                text: panel.view !== null && panel.view.searching ? qsTr("Searching…") : qsTr("Results · %1 · %2").arg(panel.view !== null ? panel.view.searchResults.length : 0).arg(panel.scopeAll ? qsTr("All chats") : qsTr("Current chat"))
                color: Theme.textPrimary
                font.pixelSize: 13
                font.bold: true
            }

            IconButton {
                objectName: "searchResultsCloseButton"
                accessibleName: qsTr("Close search results")
                boxSize: 28
                iconSize: 16
                source: "qrc:/icons/ic_close.svg"
                onClicked: panel.closeRequested()
            }
        }

        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: panel.view !== null && panel.view.searching

            BusyIndicator {
                anchors.centerIn: parent
                running: panel.view !== null && panel.view.searching
                implicitWidth: 28
                implicitHeight: 28
            }
        }

        Text {
            Layout.fillWidth: true
            Layout.fillHeight: true
            verticalAlignment: Text.AlignVCenter
            visible: panel.view !== null && !panel.view.searching && panel.view.searchResults.length === 0
            text: qsTr("No matching messages. Try another keyword.")
            color: Theme.textSecondary
            font.pixelSize: 12
            horizontalAlignment: Text.AlignHCenter
        }

        ListView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: panel.view !== null && !panel.view.searching && panel.view.searchResults.length > 0
            clip: true
            model: panel.view !== null ? panel.view.searchResults : []
            spacing: 4
            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

            delegate: Rectangle {
                required property var modelData
                width: ListView.view.width
                height: 54
                radius: Theme.radiusSmall
                color: resultArea.containsMouse ? Theme.hoverOverlay : Theme.cardBackground

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 8
                    spacing: 2

                    Text {
                        Layout.fillWidth: true
                        text: modelData.conversationName + " · " + modelData.fullTime
                        textFormat: Text.PlainText
                        color: Theme.textSecondary
                        font.pixelSize: 10
                        elide: Text.ElideRight
                    }

                    Text {
                        Layout.fillWidth: true
                        text: modelData.preview
                        textFormat: Text.PlainText
                        color: Theme.textRegular
                        font.pixelSize: 12
                        elide: Text.ElideRight
                    }
                }

                ClickArea {
                    id: resultArea
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    accessibleName: qsTr("%1, %2, %3").arg(modelData.conversationName).arg(modelData.fullTime).arg(modelData.preview)
                    accessibleDescription: qsTr("Open this message")
                    onClicked: panel.resultActivated(modelData.talker, modelData.createTime, modelData.localId)
                }
            }
        }
    }
}
