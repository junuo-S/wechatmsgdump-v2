import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window
import QtQuick.Effects
import WeChatMsgDump 1.0
import "components"
import "pages"
import "theme"

// Frameless shell: one rounded, softly shadowed surface. The caption strip is
// a transparent overlay spanning the whole width; every page column reserves
// Theme.titleBarHeight at its top, so rail / list / chat run full-bleed under
// it and the caption never reads as a separate band.
ApplicationWindow {
    id: window
    width: 780
    height: 620
    minimumWidth: 700
    // The decrypt page cannot shrink below its content; the viewer keeps its
    // own working minimum.
    minimumHeight: window.viewerMode ? 600 : Math.max(480, decryptPage.fitHeight + 2 * Theme.windowMargin)
    visible: true
    title: qsTr("WeChat Chat History Viewer")
    color: "transparent"
    flags: Qt.Window | Qt.FramelessWindowHint

    property bool viewerMode: false
    property bool quitting: false
    property bool maximized: visibility === Window.Maximized
    readonly property string coreVersion: decrypt.version
    readonly property bool viewerRegistered: viewer !== null
    readonly property string viewerState: viewer !== null ? viewer.state : "idle"
    readonly property int messageCount: viewer !== null ? viewer.messageCount : 0
    readonly property int memberCount: viewer !== null ? viewer.members.length : 0

    function openDatabasePath(path) {
        if (path === undefined || path === null || path.length === 0)
            return
        window.viewerMode = true
        viewer.openDatabase(path)
    }

    function applyModeSize(toViewer) {
        if (window.visibility === Window.Maximized || window.visibility === Window.FullScreen)
            return
        const currentScreen = window.screen
        const availableWidth = currentScreen !== null ? currentScreen.width : 1920
        const availableHeight = currentScreen !== null ? currentScreen.height : 1080
        // The viewer is a fixed working size; the decrypt page sizes the
        // window to its own content instead of stretching its cards.
        const wantedWidth = toViewer ? 1180 : decryptPage.fitWidth + 2 * Theme.windowMargin
        const wantedHeight = toViewer ? 760 : decryptPage.fitHeight + 2 * Theme.windowMargin
        const targetWidth = Math.min(wantedWidth, availableWidth - 80)
        const targetHeight = Math.min(wantedHeight, availableHeight - 80)
        const centerX = window.x + window.width / 2
        const centerY = window.y + window.height / 2
        window.width = Math.max(targetWidth, window.minimumWidth)
        window.height = Math.max(targetHeight, window.minimumHeight)
        let nextX = Math.round(centerX - window.width / 2)
        let nextY = Math.round(centerY - window.height / 2)
        if (currentScreen !== null) {
            nextX = Math.max(currentScreen.virtualX, Math.min(nextX, currentScreen.virtualX + currentScreen.width - window.width))
            nextY = Math.max(currentScreen.virtualY, Math.min(nextY, currentScreen.virtualY + currentScreen.height - window.height))
        }
        window.x = nextX
        window.y = nextY
    }

    function enterViewer() {
        window.viewerMode = true
    }

    function openFirstConversation() {
        if (viewer === null || viewer.conversations.length === 0)
            return
        window.viewerMode = true
        viewer.selectConversation(viewer.conversations[0].talker)
    }

    function openConversationAt(index) {
        if (viewer === null || index < 0 || index >= viewer.conversations.length)
            return
        window.viewerMode = true
        viewer.selectConversation(viewer.conversations[index].talker)
    }

    function searchFromOutside(keyword, currentChat) {
        if (viewer === null || keyword.length === 0)
            return
        window.viewerMode = true
        viewerPage.searchFromOutside(keyword, currentChat === true)
    }

    function openDetailsFromOutside() {
        if (!window.viewerMode)
            return
        viewerPage.openDetailsFromOutside()
    }

    function showContactsFromOutside() {
        if (viewer === null)
            return
        window.viewerMode = true
        viewerPage.showContactsFromOutside()
    }

    function openContactAtFromOutside(index) {
        if (viewer === null)
            return
        window.viewerMode = true
        viewerPage.openContactAtFromOutside(index)
    }

    function openPersonCardFromOutside(userName, fallbackName) {
        if (viewer === null || userName === undefined || userName === null || userName.length === 0)
            return
        window.viewerMode = true
        viewerPage.openPersonCardFromOutside(userName, fallbackName === undefined ? "" : fallbackName)
    }

    function showAnalyticsFromOutside(scope, rangeDays, talkers) {
        if (viewer === null)
            return
        window.viewerMode = true
        viewerPage.showAnalyticsFromOutside(scope, rangeDays, talkers)
    }

    function leaveViewer() {
        window.viewerMode = false
        if (viewer !== null)
            viewer.closeDatabase()
    }

    onViewerModeChanged: window.applyModeSize(viewerMode)

    onClosing: function(close) {
        if (window.quitting)
            return
        close.accepted = false
        window.quitting = true
        viewer.closeDatabase()
        if (decrypt.busy) {
            decrypt.cancelDecrypt()
            quitTimer.start()
        } else {
            Qt.quit()
        }
    }

    Timer {
        id: quitTimer
        interval: 3000
        repeat: false
        onTriggered: Qt.quit()
    }

    Connections {
        target: decrypt

        function onBusyChanged() {
            if (!decrypt.busy && window.quitting)
                Qt.quit()
        }

        function onEnvironmentChanged() {
            if (decrypt.wxid.length > 0)
                viewer.probeExisting(decrypt.wxid)
        }
    }

    Connections {
        target: decryptPage

        // The decrypt page is content-sized: when its natural height changes
        // (probe result, detected state) keep the window fitted to it.
        function onFitHeightChanged() {
            if (!window.viewerMode && !window.maximized && window.visible)
                window.applyModeSize(false)
        }
    }

    Item {
        id: shell
        anchors.fill: parent
        anchors.margins: window.maximized ? 0 : Theme.windowMargin

        RectangularShadow {
            anchors.fill: background
            radius: background.radius
            blur: 20
            spread: 0
            offset.y: 6
            color: Theme.shadowWindowAmbient
            visible: !window.maximized
        }

        RectangularShadow {
            anchors.fill: background
            radius: background.radius
            blur: 8
            spread: 0
            offset.y: 2
            color: Theme.shadowWindowKey
            visible: !window.maximized
        }

        RectangularShadow {
            anchors.fill: background
            radius: background.radius
            blur: 3
            spread: 0
            offset.y: 1
            color: Theme.shadowWindowContact
            visible: !window.maximized
        }

        Rectangle {
            id: background
            anchors.fill: parent
            radius: window.maximized ? 0 : Theme.radiusWindow
            color: Theme.windowBackground
            clip: true

            DecryptPage {
                id: decryptPage
                objectName: "decryptPage"
                anchors.fill: parent
                visible: !window.viewerMode
                decryptController: decrypt
                view: viewer
                shellRadius: window.maximized ? 0 : Theme.radiusWindow
                onOpenViewer: function(path) {
                    window.openDatabasePath(path)
                }
            }

            ViewerPage {
                id: viewerPage
                anchors.fill: parent
                visible: window.viewerMode
                view: viewer
                imageExporter: reportImageExporter
                shellRadius: window.maximized ? 0 : Theme.radiusWindow
                windowMargin: window.maximized ? 0 : Theme.windowMargin
                onBack: window.leaveViewer()
            }

            // Hairline outline sits above the pages so the full-bleed surfaces
            // cannot paint over it; transparent fill keeps input untouched.
            // It hugs the exact edge with the same radius as the content, so
            // the stroke and the rounded corners stay concentric — no sliver
            // of content outside the line and no mismatched corner halo.
            Rectangle {
                anchors.fill: parent
                radius: parent.radius
                color: "transparent"
                border.color: Theme.windowBorder
                border.width: 1
            }
        }

        Item {
            id: titleBar
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right
            height: Theme.titleBarHeight

            ClickArea {
                anchors.fill: parent
                keyboardFocusable: false
                onPressed: window.startSystemMove()
                onDoubleClicked: windowController.toggleMaximize()
            }

            // Caption title for the decrypt page: the product logo and name sit
            // in the caption strip, so the page below starts directly with its
            // cards. Hidden in the viewer, where the rail/list own the strip.
            RowLayout {
                visible: !window.viewerMode
                anchors.left: parent.left
                anchors.leftMargin: 14
                anchors.verticalCenter: parent.verticalCenter
                spacing: 7

                Image {
                    Layout.preferredWidth: 18
                    Layout.preferredHeight: 18
                    source: "qrc:/icons/ic_logo.svg"
                    fillMode: Image.PreserveAspectFit
                    sourceSize.width: 36
                    sourceSize.height: 36
                }

                Text {
                    text: qsTr("WeChat Chat History Viewer")
                    color: Theme.textPrimary
                    font.pixelSize: 13
                    font.weight: Font.DemiBold
                }

                Rectangle {
                    visible: window.coreVersion.length > 0
                    Layout.preferredWidth: versionText.implicitWidth + 12
                    Layout.preferredHeight: 18
                    radius: 9
                    color: Theme.cardBackground
                    border.color: Theme.windowBorder
                    border.width: 1

                    Text {
                        id: versionText
                        anchors.centerIn: parent
                        text: qsTr("Version %1").arg(window.coreVersion)
                        color: Theme.textSecondary
                        font.pixelSize: 9
                    }
                }
            }

            Row {
                anchors.right: parent.right
                anchors.rightMargin: 10
                anchors.verticalCenter: parent.verticalCenter
                spacing: 2

                WindowButton {
                    kind: "min"
                    onClicked: windowController.minimize()
                }

                WindowButton {
                    kind: window.maximized ? "restore" : "max"
                    onClicked: windowController.toggleMaximize()
                }

                WindowButton {
                    kind: "close"
                    danger: true
                    onClicked: window.close()
                }
            }
        }

        ClickArea {
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            width: 16
            height: 16
            keyboardFocusable: false
            cursorShape: Qt.SizeFDiagCursor
            onPressed: window.startSystemResize(Qt.BottomRightCorner)
        }
    }

    ReportImageExporter {
        id: reportImageExporter
    }

    WindowController {
        id: windowController
        window: window
    }

    Component.onCompleted: {
        decrypt.readWeChatProcess()
        viewer.probeExisting("")
        window.applyModeSize(false)
    }
}
