import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts

import "../theme"

Popup {
    id: dialog
    objectName: "shareDialog"
    parent: Overlay.overlay
    property url imageSource: ""
    property bool busy: false
    property bool hasImage: false
    property string errorText: ""
    property string message: ""
    property bool messageIsError: false
    property bool maximized: false
    signal copyRequested()
    signal saveRequested(url fileUrl)
    signal dismissed()
    modal: true
    focus: true
    padding: 0
    closePolicy: Popup.CloseOnEscape
    width: maximized ? parent.width : Math.min(920, parent.width - 64)
    height: maximized ? parent.height : Math.min(680, parent.height - 64)
    x: maximized ? 0 : Math.round((parent.width - width) / 2)
    y: maximized ? 0 : Math.round((parent.height - height) / 2)

    Overlay.modal: Rectangle {
        color: "#99000000"
    }

    onAboutToHide: dialog.dismissed()

    background: Rectangle {
        color: Theme.panelBackground
        radius: dialog.maximized ? 0 : Theme.radiusCard
        border.width: dialog.maximized ? 0 : 1
        border.color: Theme.inputBorder
    }

    contentItem: ColumnLayout {
        spacing: 0

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 48
            color: Theme.cardBackground

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 16
                anchors.rightMargin: 8
                spacing: 8

                Text {
                    text: qsTr("Share analytics image")
                    color: Theme.textPrimary
                    font.pixelSize: Theme.fontBody
                    font.bold: true
                    Layout.fillWidth: true
                }

                IconButton {
                    objectName: "shareDialogCloseButton"
                    source: "qrc:/icons/ic_close.svg"
                    iconSize: 18
                    boxSize: 30
                    onClicked: dialog.close()
                }
            }
        }

        ImageViewer {
            id: viewer
            Layout.fillWidth: true
            Layout.fillHeight: true
            imageSource: dialog.imageSource
            maximized: dialog.maximized
            placeholderText: qsTr("Generating preview...")
            errorText: dialog.errorText
            onMaximizeRequested: dialog.maximized = !dialog.maximized
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 60
            color: Theme.cardBackground

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 16
                anchors.rightMargin: 16
                spacing: 10

                Text {
                    objectName: "shareDialogMessage"
                    Layout.fillWidth: true
                    text: dialog.message
                    color: dialog.messageIsError ? Theme.danger : Theme.textSecondary
                    font.pixelSize: Theme.fontSmall
                    elide: Text.ElideRight
                }

                ActionButton {
                    objectName: "shareCopyButton"
                    label: qsTr("Copy image")
                    primary: true
                    fontSize: Theme.fontSmall
                    Layout.preferredWidth: 100
                    enabled: dialog.hasImage && !dialog.busy
                    onClicked: dialog.copyRequested()
                }

                ActionButton {
                    objectName: "shareSaveButton"
                    label: qsTr("Save image")
                    primary: false
                    fontSize: Theme.fontSmall
                    Layout.preferredWidth: 100
                    enabled: dialog.hasImage && !dialog.busy
                    onClicked: saveDialog.open()
                }
            }
        }
    }

    FileDialog {
        id: saveDialog
        title: qsTr("Save image")
        fileMode: FileDialog.SaveFile
        defaultSuffix: "png"
        nameFilters: [qsTr("PNG images (*.png)")]
        onAccepted: dialog.saveRequested(saveDialog.selectedFile)
    }
}
