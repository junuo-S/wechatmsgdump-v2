import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import "../components"
import "../theme"

// Decrypt / environment landing page in the WeChat neutral palette. The product
// title and logo live in the caption strip, so this page is a single static,
// content-sized column of three cards. No Flickable and no stretched card: the
// shell sizes the window to fitHeight, and every card hugs its own content in
// each state, so the page never leaves dead empty fields or scroll bars.
// All behaviour is unchanged from the original page.
Item {
    id: page
    property var decryptController
    property var view
    // Outer window corner radius; 0 while maximized. Only the full-bleed page
    // surface rounds its corners — cards stay inset and never touch them.
    property real shellRadius: 0
    // Natural size of the page content, used by the shell to size the decrypt
    // window to the cards instead of stretching the cards into a fixed window.
    readonly property real fitWidth: 700 + 32
    readonly property real fitHeight: Theme.titleBarHeight + 16 + Math.ceil(column.implicitHeight) + 16
    property bool resultVisible: false
    property bool resultSuccess: false
    property string resultMessage: ""
    property string resultPath: ""
    signal openViewer(string path)

    readonly property bool hasResult: resultVisible && resultSuccess
    readonly property bool detected: view !== null && view.detected === true
    readonly property bool probing: view !== null && view.state === "probing"
    readonly property string viewError: view !== null && view.state === "error" ? view.errorText : ""
    readonly property string detectedPath: view !== null ? view.detectedPath : ""

    function startDecryptFlow() {
        if (page.view !== null)
            page.view.closeDatabase()
        page.resultVisible = false
        page.resultSuccess = false
        page.resultMessage = ""
        page.resultPath = ""
        page.decryptController.startDecrypt()
    }

    Connections {
        target: page.decryptController

        function onSucceeded(outputPath, done, total) {
            page.resultSuccess = true
            page.resultMessage = qsTr("Decryption complete: %1 / %2").arg(done).arg(total)
            page.resultPath = outputPath
            page.resultVisible = true
            if (page.view)
                page.view.probeExisting(page.decryptController.wxid)
        }

        function onFailed(message) {
            page.resultSuccess = false
            page.resultMessage = message
            page.resultPath = ""
            page.resultVisible = true
        }
    }

    FileDialog {
        id: databaseDialog
        title: qsTr("Select merged WeChat database")
        nameFilters: [qsTr("WeChat databases (*.db)"), qsTr("All files (*)")]
        onAccepted: page.openViewer(databaseDialog.selectedFile)
    }

    Rectangle {
        anchors.fill: parent
        radius: page.shellRadius
        color: Theme.pageBackground
    }

    // The product title and logo live in the caption strip (Main.qml), so the
    // page starts right under it with a single compact, content-sized column.
    ColumnLayout {
        id: column
        anchors.top: parent.top
        anchors.topMargin: Theme.titleBarHeight + 16
        x: Math.max(16, (parent.width - width) / 2)
        width: Math.min(parent.width - 32, 700)
        spacing: 12

        Card {
            id: environmentCard
            Layout.fillWidth: true
            Layout.preferredHeight: environmentColumn.implicitHeight + 32

            ColumnLayout {
                id: environmentColumn
                anchors.fill: parent
                anchors.margins: 16
                spacing: 10

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    Rectangle {
                        width: 8
                        height: 8
                        radius: 4
                        color: page.decryptController.wxid.length > 0 ? Theme.accent : Theme.disabledText
                    }

                    Text {
                        Layout.fillWidth: true
                        text: qsTr("Current Environment")
                        color: Theme.textPrimary
                        font.pixelSize: 14
                        font.weight: Font.DemiBold
                    }

                    IconButton {
                        objectName: "environmentRefreshButton"
                        accessibleName: qsTr("Refresh WeChat environment")
                        boxSize: 24
                        iconSize: 16
                        hoverColor: Theme.listBackground
                        source: "qrc:/icons/ic_refresh.svg"
                        opacity: page.decryptController.busy ? 0.4 : 1.0
                        onClicked: {
                            if (!page.decryptController.busy)
                                page.decryptController.readWeChatProcess()
                        }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 1
                    color: Theme.hairline
                }

                GridLayout {
                    Layout.fillWidth: true
                    columns: 2
                    columnSpacing: 8
                    rowSpacing: 8

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 46
                        radius: Theme.radiusMedium
                        color: Theme.listBackground

                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 10
                            spacing: 3

                            Text { text: qsTr("WeChat Version"); color: Theme.textSecondary; font.pixelSize: 10 }
                            Text {
                                Layout.fillWidth: true
                                text: page.decryptController.versionText.length > 0 ? page.decryptController.versionText : "—"
                                color: Theme.textRegular
                                font.pixelSize: 12
                                elide: Text.ElideRight
                            }
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 46
                        radius: Theme.radiusMedium
                        color: Theme.listBackground

                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 10
                            spacing: 3

                            Text { text: qsTr("Account"); color: Theme.textSecondary; font.pixelSize: 10 }
                            Text {
                                Layout.fillWidth: true
                                text: page.decryptController.wxid.length > 0 ? page.decryptController.wxid : qsTr("Not signed in")
                                color: page.decryptController.wxid.length > 0 ? Theme.textRegular : Theme.textSecondary
                                font.pixelSize: 12
                                elide: Text.ElideRight
                            }
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 46
                        radius: Theme.radiusMedium
                        color: Theme.listBackground

                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 10
                            spacing: 3

                            Text { text: qsTr("Data Directory"); color: Theme.textSecondary; font.pixelSize: 10 }
                            Text {
                                Layout.fillWidth: true
                                text: page.decryptController.dataPath.length > 0 ? page.decryptController.dataPath : "—"
                                color: Theme.textRegular
                                font.pixelSize: 12
                                elide: Text.ElideMiddle
                            }
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 46
                        radius: Theme.radiusMedium
                        color: Theme.listBackground

                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 10
                            spacing: 3

                            Text { text: qsTr("Install Path"); color: Theme.textSecondary; font.pixelSize: 10 }
                            Text {
                                Layout.fillWidth: true
                                text: page.decryptController.installPath.length > 0 ? page.decryptController.installPath : "—"
                                color: Theme.textRegular
                                font.pixelSize: 12
                                elide: Text.ElideMiddle
                            }
                        }
                    }
                }
            }
        }

        Card {
            id: viewerCard
            Layout.fillWidth: true
            Layout.preferredHeight: viewerColumn.implicitHeight + 32

            ColumnLayout {
                id: viewerColumn
                anchors.fill: parent
                anchors.margins: 16
                spacing: 10

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10

                    Text {
                        Layout.fillWidth: true
                        text: qsTr("Browse Existing Records")
                        color: Theme.textPrimary
                        font.pixelSize: 14
                        font.weight: Font.DemiBold
                    }

                    Rectangle {
                        implicitWidth: statusLabel.implicitWidth + 20
                        implicitHeight: 22
                        radius: 11
                        color: page.detected ? "#E8F7EE" : Theme.listBackground

                        Text {
                            id: statusLabel
                            anchors.centerIn: parent
                            text: page.probing ? qsTr("Checking") : (page.detected ? qsTr("Ready") : qsTr("Not Detected"))
                            color: page.detected ? Theme.accent : Theme.textSecondary
                            font.pixelSize: 10
                        }
                    }

                    BusyIndicator {
                        visible: page.probing
                        running: page.probing
                        implicitWidth: 16
                        implicitHeight: 16
                    }
                }

                Item {
                    id: viewerBody
                    Layout.fillWidth: true
                    Layout.preferredHeight: Math.max(detectedColumn.implicitHeight, emptyColumn.implicitHeight)

                    ColumnLayout {
                        id: detectedColumn
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.top: parent.top
                        spacing: 10
                        visible: page.detected

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 30
                            radius: Theme.radiusMedium
                            color: Theme.listBackground

                            Text {
                                anchors.fill: parent
                                anchors.leftMargin: 10
                                anchors.rightMargin: 10
                                verticalAlignment: Text.AlignVCenter
                                text: page.detectedPath
                                color: Theme.textSecondary
                                font.pixelSize: 11
                                elide: Text.ElideMiddle
                            }
                        }

                        Text {
                            visible: page.view !== null && page.view.detectedSource.length > 0
                            Layout.fillWidth: true
                            text: page.view !== null ? qsTr("Source · %1").arg(page.view.detectedSource) : ""
                            color: Theme.textSecondary
                            font.pixelSize: 10
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            Layout.topMargin: 4
                            spacing: 10

                            ActionButton {
                                implicitWidth: 132
                                implicitHeight: 36
                                fontSize: 12
                                label: qsTr("Start Browsing")
                                enabled: !page.decryptController.busy
                                onClicked: page.openViewer(page.detectedPath)
                            }

                            ActionButton {
                                implicitWidth: 132
                                implicitHeight: 36
                                fontSize: 12
                                primary: false
                                label: qsTr("Change Database")
                                enabled: !page.decryptController.busy
                                onClicked: databaseDialog.open()
                            }

                            Text {
                                text: qsTr("Detect Again")
                                color: (page.probing || page.decryptController.busy) ? Theme.disabledText : Theme.accent
                                font.pixelSize: 11

                                ClickArea {
                                    accessibleName: qsTr("Detect WeChat environment again")
                                    anchors.fill: parent
                                    anchors.margins: -6
                                    cursorShape: Qt.PointingHandCursor
                                    enabled: !page.probing && !page.decryptController.busy
                                    onClicked: {
                                        if (page.view)
                                            page.view.probeExisting(page.decryptController.wxid)
                                    }
                                }
                            }

                            Item { Layout.fillWidth: true }
                        }
                    }

                    ColumnLayout {
                        id: emptyColumn
                        anchors.top: parent.top
                        anchors.horizontalCenter: parent.horizontalCenter
                        spacing: 8
                        visible: !page.detected

                        Image {
                            Layout.alignment: Qt.AlignHCenter
                            Layout.preferredWidth: 34
                            Layout.preferredHeight: 34
                            source: "qrc:/icons/ic_folder.svg"
                            fillMode: Image.PreserveAspectFit
                            sourceSize.width: 68
                            sourceSize.height: 68
                            opacity: 0.45
                            visible: !page.probing && page.viewError.length === 0
                        }

                        BusyIndicator {
                            Layout.alignment: Qt.AlignHCenter
                            visible: page.probing
                            running: page.probing
                            implicitWidth: 24
                            implicitHeight: 24
                        }

                        Text {
                            Layout.preferredWidth: 360
                            Layout.alignment: Qt.AlignHCenter
                            horizontalAlignment: Text.AlignHCenter
                            text: page.probing ? qsTr("Checking decrypted databases…") : (page.viewError.length > 0 ? page.viewError : qsTr("No decryption result yet. Decrypt first or select a database file manually."))
                            color: page.viewError.length > 0 ? Theme.danger : Theme.textSecondary
                            font.pixelSize: 11
                            wrapMode: Text.Wrap
                        }

                        RowLayout {
                            Layout.alignment: Qt.AlignHCenter
                            spacing: 14
                            visible: !page.probing

                            ActionButton {
                                implicitWidth: 150
                                implicitHeight: 34
                                fontSize: 12
                                label: qsTr("Select Database File")
                                enabled: !page.decryptController.busy
                                onClicked: databaseDialog.open()
                            }

                            Text {
                                text: qsTr("Detect Again")
                                color: (page.probing || page.decryptController.busy) ? Theme.disabledText : Theme.accent
                                font.pixelSize: 11

                                ClickArea {
                                    accessibleName: qsTr("Detect WeChat environment again")
                                    anchors.fill: parent
                                    anchors.margins: -6
                                    cursorShape: Qt.PointingHandCursor
                                    enabled: !page.probing && !page.decryptController.busy
                                    onClicked: {
                                        if (page.view)
                                            page.view.probeExisting(page.decryptController.wxid)
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }

        Card {
            id: decryptCard
            Layout.fillWidth: true
            // Fixed-height card in every state: the status text swaps between
            // description / stage / result in place, and progress is a hairline
            // pinned to the card's bottom edge, so starting or finishing a
            // decrypt never changes the page height (no scroll jump).
            Layout.preferredHeight: 104

            RowLayout {
                id: decryptRow
                anchors.fill: parent
                anchors.margins: 16
                spacing: 16

                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.alignment: Qt.AlignVCenter
                    spacing: 6

                    RowLayout {
                        spacing: 8

                        Image {
                            Layout.preferredWidth: 16
                            Layout.preferredHeight: 16
                            source: "qrc:/icons/ic_logo.svg"
                            fillMode: Image.PreserveAspectFit
                            sourceSize.width: 32
                            sourceSize.height: 32
                        }

                        Text {
                            text: qsTr("Decrypted Data")
                            color: Theme.textPrimary
                            font.pixelSize: 13
                            font.weight: Font.DemiBold
                        }

                        Text {
                            visible: page.decryptController.busy
                            text: Math.round(page.decryptController.progress * 100) + "%"
                            color: Theme.accent
                            font.pixelSize: 11
                        }
                    }

                    Text {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 30
                        verticalAlignment: Text.AlignTop
                        text: page.decryptController.busy
                              ? page.decryptController.stageText
                              : (page.resultVisible
                                 ? page.resultMessage
                                 : qsTr("Read the key from running WeChat, then decrypt and merge into a viewable database."))
                        color: page.decryptController.busy
                               ? Theme.textSecondary
                               : (page.resultVisible
                                  ? (page.resultSuccess ? Theme.accent : Theme.danger)
                                  : Theme.textSecondary)
                        font.pixelSize: 11
                        wrapMode: Text.Wrap
                        maximumLineCount: 2
                        elide: Text.ElideRight
                    }

                    // Reserved slot keeps the text above from shifting when a
                    // result path appears at the end of a run.
                    Item {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 13

                        Text {
                            anchors.fill: parent
                            verticalAlignment: Text.AlignTop
                            visible: page.resultVisible && page.resultPath.length > 0
                            text: page.resultVisible ? page.resultPath : ""
                            color: Theme.textSecondary
                            font.pixelSize: 10
                            elide: Text.ElideMiddle
                        }
                    }
                }

                ColumnLayout {
                    Layout.alignment: Qt.AlignVCenter
                    spacing: 6

                    ActionButton {
                        objectName: "startDecryptButton"
                        visible: !page.decryptController.busy
                        implicitWidth: 136
                        implicitHeight: 34
                        fontSize: 12
                        label: page.hasResult ? qsTr("Decrypt Again") : qsTr("Start Decryption")
                        onClicked: page.startDecryptFlow()
                    }

                    ActionButton {
                        objectName: "cancelDecryptButton"
                        visible: page.decryptController.busy
                        implicitWidth: 136
                        implicitHeight: 34
                        fontSize: 12
                        primary: false
                        label: qsTr("Cancel Decryption")
                        onClicked: page.decryptController.cancelDecrypt()
                    }

                    Text {
                        visible: !page.decryptController.busy && !page.hasResult
                        Layout.alignment: Qt.AlignHCenter
                        text: qsTr("Keep WeChat signed in")
                        color: Theme.textSecondary
                        font.pixelSize: 10
                    }
                }
            }

            // Progress hairline: costs no layout space and sits just inside the
            // card edge (margins clear the rounded corners).
            Item {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                anchors.leftMargin: 17
                anchors.rightMargin: 17
                anchors.bottomMargin: 1
                height: 3
                visible: page.decryptController.busy
                clip: true

                Rectangle {
                    anchors.fill: parent
                    radius: 1.5
                    color: Theme.hairline
                }

                Rectangle {
                    width: parent.width * Math.max(0, Math.min(1, page.decryptController.progress))
                    height: parent.height
                    radius: 1.5
                    color: Theme.accent

                    Behavior on width { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } }
                }
            }
        }
    }
}
