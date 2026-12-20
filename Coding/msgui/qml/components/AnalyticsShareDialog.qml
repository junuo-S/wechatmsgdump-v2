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
    property real shellRadius: 0
    property real windowMargin: 0
    readonly property real shellWidth: parent !== null ? Math.max(0, parent.width - 2 * dialog.windowMargin) : 0
    readonly property real shellHeight: parent !== null ? Math.max(0, parent.height - 2 * dialog.windowMargin) : 0
    readonly property real panelWidth: dialog.maximized ? dialog.shellWidth : Math.max(0, Math.min(920, dialog.shellWidth - 64))
    readonly property real panelHeight: dialog.maximized ? dialog.shellHeight : Math.max(0, Math.min(680, dialog.shellHeight - 64))
    signal copyRequested()
    signal saveRequested(url fileUrl)
    signal dismissed()
    modal: true
    focus: true
    padding: 0
    closePolicy: Popup.CloseOnEscape
    width: shellWidth
    height: shellHeight
    x: Math.round(dialog.windowMargin)
    y: Math.round(dialog.windowMargin)

    Overlay.modal: Rectangle {
        color: "transparent"

        ClickArea {
            anchors.fill: parent
            acceptedButtons: Qt.AllButtons
            keyboardFocusable: false
            accessibleRole: Accessible.NoRole
        }
    }

    onAboutToHide: dialog.dismissed()

    background: Rectangle {
        color: "transparent"
    }

    contentItem: Item {
        Rectangle {
            objectName: "shareDialogScrim"
            anchors.fill: parent
            color: "#99000000"
            radius: dialog.maximized ? 0 : dialog.shellRadius
        }

        Rectangle {
            id: panel
            objectName: "shareDialogPanel"
            anchors.centerIn: parent
            width: dialog.panelWidth
            height: dialog.panelHeight
            color: Theme.panelBackground
            radius: dialog.maximized ? 0 : Theme.radiusCard
            border.width: dialog.maximized ? 0 : 1
            border.color: Theme.inputBorder
            clip: true

            ColumnLayout {
                anchors.fill: parent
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
                            accessibleName: qsTr("Close share preview")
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
                    placeholderText: qsTr("Generating preview...")
                    errorText: dialog.errorText
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 60
                    color: Theme.cardBackground

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 12
                        anchors.rightMargin: 16
                        spacing: 8

                        ActionButton {
                            objectName: "viewerZoomOut"
                            label: "−"
                            primary: false
                            fontSize: 16
                            Layout.preferredWidth: 32
                            Layout.preferredHeight: 28
                            enabled: dialog.hasImage && viewer.imageReady
                            onClicked: viewer.zoomOut()
                        }

                        Text {
                            objectName: "viewerZoomLabel"
                            Layout.preferredWidth: 52
                            horizontalAlignment: Text.AlignHCenter
                            text: qsTr("%1%").arg(Math.round(viewer.scale * 100))
                            color: Theme.textSecondary
                            font.pixelSize: Theme.fontSmall
                        }

                        ActionButton {
                            objectName: "viewerZoomIn"
                            label: "+"
                            primary: false
                            fontSize: 16
                            Layout.preferredWidth: 32
                            Layout.preferredHeight: 28
                            enabled: dialog.hasImage && viewer.imageReady
                            onClicked: viewer.zoomIn()
                        }

                        IconButton {
                            objectName: "viewerMaximizeButton"
                            accessibleName: dialog.maximized ? qsTr("Restore preview") : qsTr("Maximize preview")
                            source: dialog.maximized ? "qrc:/icons/ic_restore.svg" : "qrc:/icons/ic_maximize.svg"
                            iconSize: 18
                            boxSize: 30
                            onClicked: {
                                dialog.maximized = !dialog.maximized
                                viewer.resetView()
                            }
                        }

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
