import QtQuick
import QtQuick.Controls
import QtQuick.Effects
import QtQuick.Window
import WeChatMsgDump 1.0
import "components"
import "pages"

ApplicationWindow {
    id: window
    width: 820
    height: 760
    minimumWidth: 700
    minimumHeight: 600
    visible: true
    title: qsTr("WeChat Chat History Viewer")
    color: "transparent"
    flags: Qt.Window | Qt.FramelessWindowHint

    property bool viewerMode: false
    property bool quitting: false
    property bool maximized: visibility === Window.Maximized
    property real restoreWidth: 820
    property real restoreHeight: 760
    readonly property string coreVersion: core.version
    readonly property bool viewerRegistered: view !== null
    readonly property string viewerState: view !== null ? view.state : "idle"
    readonly property int messageCount: view !== null ? view.messageCount : 0

    function openDatabasePath(path) {
        if (path === undefined || path === null || path.length === 0)
            return
        window.viewerMode = true
        view.openDatabase(path)
    }

    function applyModeSize(toViewer) {
        if (window.visibility === Window.Maximized || window.visibility === Window.FullScreen)
            return
        const currentScreen = window.screen
        const availableWidth = currentScreen !== null ? currentScreen.width : 1920
        const availableHeight = currentScreen !== null ? currentScreen.height : 1080
        const wantedWidth = toViewer ? 1180 : window.restoreWidth
        const wantedHeight = toViewer ? 760 : window.restoreHeight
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
        if (view === null || view.conversations.length === 0)
            return
        window.viewerMode = true
        view.selectConversation(view.conversations[0].talker)
    }

    function openConversationAt(index) {
        if (view === null || index < 0 || index >= view.conversations.length)
            return
        window.viewerMode = true
        view.selectConversation(view.conversations[index].talker)
    }

    function searchFromOutside(keyword) {
        if (view === null || keyword.length === 0)
            return
        window.viewerMode = true
        viewerPage.searchFromOutside(keyword)
    }

    function leaveViewer() {
        window.viewerMode = false
        if (view !== null)
            view.closeDatabase()
    }

    function toggleMaximize() {
        if (window.visibility === Window.Maximized)
            window.showNormal()
        else
            window.showMaximized()
    }

    onViewerModeChanged: {
        if (viewerMode) {
            window.restoreWidth = window.width
            window.restoreHeight = window.height
        }
        window.applyModeSize(viewerMode)
    }

    onClosing: function(close) {
        if (window.quitting)
            return
        close.accepted = false
        window.quitting = true
        view.closeDatabase()
        if (core.busy) {
            core.cancelDecrypt()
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
        target: core

        function onBusyChanged() {
            if (!core.busy && window.quitting)
                Qt.quit()
        }
    }

    Item {
        id: cardHost
        anchors.fill: parent
        anchors.margins: window.maximized ? 0 : 34

        RectangularShadow {
            anchors.fill: background
            radius: background.radius
            blur: 48
            spread: 2
            offset.y: 10
            color: "#30000000"
            visible: !window.maximized
        }

        RectangularShadow {
            anchors.fill: background
            radius: background.radius
            blur: 16
            spread: 0
            offset.y: 3
            color: "#66000000"
            visible: !window.maximized
        }

        Rectangle {
            id: background
            anchors.fill: parent
            radius: window.maximized ? 0 : 18
            color: "#FFFFFF"

            Rectangle {
                anchors.fill: parent
                radius: parent.radius
                visible: !window.viewerMode
                gradient: Gradient {
                    GradientStop { position: 0.0; color: "#FFF1F7" }
                    GradientStop { position: 0.55; color: "#F7F2FF" }
                    GradientStop { position: 1.0; color: "#EEF6FF" }
                }
            }
        }

        Rectangle {
            anchors.fill: background
            anchors.margins: 1
            radius: background.radius
            color: "transparent"
            border.color: window.viewerMode ? "#EFE6F2" : "#F0DDE9"
            border.width: 1
        }

        Item {
            id: titleBar
            anchors.top: background.top
            anchors.left: background.left
            anchors.right: background.right
            height: 48

            MouseArea {
                anchors.fill: parent
                onPressed: window.startSystemMove()
                onDoubleClicked: window.toggleMaximize()
            }


            Row {
                anchors.right: parent.right
                anchors.rightMargin: 10
                anchors.verticalCenter: parent.verticalCenter
                spacing: 4

                WindowButton {
                    kind: "min"
                    onClicked: window.showMinimized()
                }

                WindowButton {
                    kind: window.maximized ? "restore" : "max"
                    onClicked: window.toggleMaximize()
                }

                WindowButton {
                    kind: "close"
                    danger: true
                    onClicked: window.close()
                }
            }
        }

        Item {
            id: contentArea
            anchors.fill: background
            anchors.topMargin: window.viewerMode ? 48 : 56
            anchors.leftMargin: window.viewerMode ? 0 : 20
            anchors.rightMargin: window.viewerMode ? 0 : 20
            anchors.bottomMargin: window.viewerMode ? 0 : 18

            DecryptPage {
                id: decryptPage
                anchors.fill: parent
                visible: !window.viewerMode
                core: core
                view: view
                onOpenViewer: function(path) {
                    window.openDatabasePath(path)
                }
            }

            ViewerPage {
                id: viewerPage
                anchors.fill: parent
                visible: window.viewerMode
                view: view
                onBack: window.leaveViewer()
            }
        }

        MouseArea {
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            width: 16
            height: 16
            cursorShape: Qt.SizeFDiagCursor
            onPressed: window.startSystemResize(Qt.BottomRightCorner)
        }
    }
    CoreClient {
        id: core

        onEnvironmentChanged: {
            if (core.wxid.length > 0)
                view.probeExisting(core.wxid)
        }
    }

    ViewClient {
        id: view
    }

    Component.onCompleted: {
        core.readWeChatProcess()
        view.probeExisting("")
    }
}
