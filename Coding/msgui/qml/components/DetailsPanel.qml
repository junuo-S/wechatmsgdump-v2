import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../theme"

// Right-hand conversation info drawer (WeChat side-panel styling).
Rectangle {
    id: panel
    property var view: null
    property string kindText: ""
    property real cornerRadius: 0
    readonly property bool showsMembers: panel.view !== null && panel.view.currentKind === 2

    signal personRequested(string userName, string fallbackName, var anchor)

    color: Theme.panelBackground
    radius: panel.cornerRadius

    TextEdit {
        id: clip
        visible: false
    }

    function copyText(value) {
        if (value === undefined || value === null || value.length === 0)
            return
        clip.text = value
        clip.selectAll()
        clip.copy()
    }

    ColumnLayout {
        objectName: "detailsColumn"
        anchors.fill: parent
        anchors.margins: 12
        anchors.topMargin: Theme.titleBarHeight + 12
        spacing: 10

        Text {
            objectName: "detailsTitle"
            Layout.fillWidth: true
            text: qsTr("Conversation Info")
            color: Theme.textPrimary
            font.pixelSize: 14
            font.bold: true
        }

        RowLayout {
            objectName: "detailsProfileRow"
            Layout.fillWidth: true
            spacing: 10

            Avatar {
                id: talkerAvatar
                diameter: 44
                displayName: panel.view !== null ? panel.view.currentTitle : ""
                userName: panel.view !== null ? panel.view.currentTalker : ""
                view: panel.view
                clickable: userName.length > 0
                onClicked: panel.personRequested(talkerAvatar.userName, talkerAvatar.displayName, talkerAvatar)
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2

                Text {
                    Layout.fillWidth: true
                    text: panel.view !== null ? panel.view.currentTitle : ""
                    color: Theme.textPrimary
                    font.pixelSize: 13
                    font.bold: true
                    elide: Text.ElideRight
                }

                Text {
                    Layout.fillWidth: true
                    text: panel.kindText
                    color: Theme.textSecondary
                    font.pixelSize: 11
                }
            }
        }

        Card {
            objectName: "detailsIdCard"
            Layout.fillWidth: true
            Layout.preferredHeight: talkerColumn.implicitHeight + 16
            radius: Theme.radiusMedium

            ColumnLayout {
                id: talkerColumn
                anchors.fill: parent
                anchors.margins: 12
                spacing: 4

                Text {
                    text: qsTr("Conversation ID")
                    color: Theme.textSecondary
                    font.pixelSize: 10
                }

                Text {
                    Layout.fillWidth: true
                    text: panel.view !== null ? panel.view.currentTalker : ""
                    color: Theme.textRegular
                    font.pixelSize: 11
                    wrapMode: Text.WrapAnywhere
                }

                Text {
                    text: qsTr("Click to copy")
                    color: Theme.accent
                    font.pixelSize: 10
                    ClickArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        accessibleName: qsTr("Copy conversation ID")
                        onClicked: panel.copyText(panel.view !== null ? panel.view.currentTalker : "")
                    }
                }
            }
        }

        Card {
            objectName: "detailsDatabaseCard"
            Layout.fillWidth: true
            Layout.preferredHeight: infoColumn.implicitHeight + 16
            radius: Theme.radiusMedium

            ColumnLayout {
                id: infoColumn
                anchors.fill: parent
                anchors.margins: 12
                spacing: 4

                Text {
                    text: qsTr("Database")
                    color: Theme.textSecondary
                    font.pixelSize: 10
                }

                Text {
                    Layout.fillWidth: true
                    text: panel.view !== null ? panel.view.versionLabel : ""
                    color: Theme.textRegular
                    font.pixelSize: 11
                }

                Text {
                    Layout.fillWidth: true
                    text: panel.view !== null ? panel.view.databasePath : ""
                    color: Theme.textSecondary
                    font.pixelSize: 10
                    wrapMode: Text.WrapAnywhere
                }

                Text {
                    Layout.fillWidth: true
                    text: panel.view !== null && panel.view.selfName.length > 0 ? qsTr("Me: %1").arg(panel.view.selfName) : ""
                    color: Theme.textSecondary
                    font.pixelSize: 10
                }
            }
        }

        Text {
            objectName: "detailsMembersTitle"
            visible: panel.showsMembers
            Layout.fillWidth: true
            text: qsTr("Members (%1)").arg(panel.view !== null ? panel.view.members.length : 0)
            color: Theme.textPrimary
            font.pixelSize: 12
            font.bold: true
        }

        ListView {
            objectName: "detailsMembersList"
            visible: panel.showsMembers
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: panel.view !== null ? panel.view.members : []
            spacing: 2
            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

            delegate: RowLayout {
                required property var modelData
                width: ListView.view.width
                height: 34
                spacing: 8

                Avatar {
                    id: memberAvatar
                    diameter: 24
                    displayName: modelData.name
                    userName: modelData.userName
                    view: panel.view
                    clickable: true
                    onClicked: panel.personRequested(memberAvatar.userName, memberAvatar.displayName, memberAvatar)
                }

                Text {
                    Layout.fillWidth: true
                    text: modelData.name
                    color: Theme.textRegular
                    font.pixelSize: 11
                    elide: Text.ElideRight
                }
            }
        }

        // Without a vertical fill item the layout spreads spare height between
        // every row; non-group chats keep the info block packed at the top.
        Item {
            objectName: "detailsFiller"
            visible: !panel.showsMembers
            Layout.fillWidth: true
            Layout.fillHeight: true
        }
    }
}
