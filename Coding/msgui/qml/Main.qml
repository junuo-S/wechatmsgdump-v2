import QtQuick
import QtQuick.Controls
import QtQuick.Effects
import QtQuick.Layouts
import QtQuick.Window
import WeChatMsgDump 1.0

ApplicationWindow {
    id: window
    property bool resultVisible: false
    property bool resultSuccess: false
    property string resultMessage: ""
    property string resultPath: ""
    width: 680
    height: 600
    minimumWidth: 620
    minimumHeight: 500
    visible: true
    property bool quitting: false
    onClosing: (close) => {
        if (!core.busy) {
            close.accepted = true
            core.cancelDecrypt()
            Qt.quit()
            return
        }
        close.accepted = false
        window.quitting = true
        core.cancelDecrypt()
    }
    Timer {
        interval: 30000
        running: window.quitting
        onTriggered: Qt.quit()
    }
    Connections {
        target: core
        function onBusyChanged() {
            if (!core.busy && window.quitting)
                Qt.quit()
        }
    }
    title: qsTr("WeChatMsgDump")
    flags: Qt.Window | Qt.FramelessWindowHint
    color: "transparent"
    property string coreVersion: core.version
    property bool needsRestart: core.versionText.startsWith("4.")

    function startDecryptFlow() {
        window.resultVisible = false
        window.resultSuccess = false
        window.resultMessage = ""
        window.resultPath = ""
        core.startDecrypt()
    }

    function openViewer() {
        // Viewer entry point reserved for a later change.
    }

    component PillButton: Item {
        id: control
        property string label
        property bool primary: true
        property int fontSize: primary ? 15 : 13
        signal clicked()
        implicitWidth: 200
        implicitHeight: 46
        opacity: enabled ? 1.0 : 0.45

        Rectangle {
            anchors.fill: parent
            radius: height / 2
            antialiasing: true
            visible: control.primary
            gradient: Gradient {
                GradientStop { position: 0.0; color: area.pressed ? "#F06FA0" : (area.containsMouse ? "#FF8DB5" : "#FF9DC0") }
                GradientStop { position: 1.0; color: area.pressed ? "#8F6FE6" : (area.containsMouse ? "#A98CFF" : "#B99CFF") }
            }
        }

        Rectangle {
            anchors.fill: parent
            radius: height / 2
            antialiasing: true
            visible: !control.primary
            color: area.pressed ? "#FFE3F0" : (area.containsMouse ? "#FFF0F6" : "#FFFFFF")
            border.color: "#F3BFD6"
            border.width: 1
        }

        Text {
            anchors.centerIn: parent
            text: control.label
            color: control.primary ? "#FFFFFF" : "#D4689B"
            font.pixelSize: control.fontSize
            font.bold: control.primary
        }

        MouseArea {
            id: area
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            enabled: control.enabled
            onClicked: control.clicked()
        }
    }

    component WindowButton: Rectangle {
        id: windowButton
        property string kind: "close"
        property bool danger: false
        signal clicked()
        width: 32
        height: 32
        radius: 8
        color: area.containsMouse ? (windowButton.danger ? "#E05A7A" : "#F3E6F0") : "transparent"
        readonly property color strokeColor: windowButton.danger && area.containsMouse ? "#FFFFFF" : "#8B7A95"

        Item {
            anchors.centerIn: parent
            width: 12
            height: 12

            Rectangle {
                visible: windowButton.kind === "min"
                anchors.centerIn: parent
                width: 10
                height: 1.4
                color: windowButton.strokeColor
            }

            Rectangle {
                visible: windowButton.kind === "max"
                anchors.centerIn: parent
                width: 10
                height: 10
                radius: 2
                color: "transparent"
                border.color: windowButton.strokeColor
                border.width: 1.4
            }

            Rectangle {
                visible: windowButton.kind === "restore"
                x: 1
                y: 3
                width: 8
                height: 7
                radius: 1
                color: "transparent"
                border.color: windowButton.strokeColor
                border.width: 1.2
            }

            Rectangle {
                visible: windowButton.kind === "restore"
                x: 4
                y: 1
                width: 8
                height: 7
                radius: 1
                color: "transparent"
                border.color: windowButton.strokeColor
                border.width: 1.2
            }

            Rectangle {
                visible: windowButton.kind === "close"
                anchors.centerIn: parent
                width: 12
                height: 1.4
                color: windowButton.strokeColor
                rotation: 45
            }

            Rectangle {
                visible: windowButton.kind === "close"
                anchors.centerIn: parent
                width: 12
                height: 1.4
                color: windowButton.strokeColor
                rotation: -45
            }
        }

        MouseArea {
            id: area
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: windowButton.clicked()
        }
    }

    Rectangle {
        id: titleBar
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.leftMargin: 10
        anchors.rightMargin: 10
        anchors.topMargin: 10
        height: 48
        color: "transparent"
        z: 10

        MouseArea {
            anchors.fill: parent
            onPressed: window.startSystemMove()
            onDoubleClicked: window.visibility === Window.Maximized ? window.showNormal() : window.showMaximized()
        }

        RowLayout {
            anchors.left: parent.left
            anchors.leftMargin: 16
            anchors.verticalCenter: parent.verticalCenter
            spacing: 8

            Image {
                source: "qrc:/icons/wechat.png"
                Layout.preferredWidth: 22
                Layout.preferredHeight: 22
                fillMode: Image.PreserveAspectFit
            }

            Label {
                text: qsTr("WeChatMsgDump")
                color: "#7C6A88"
                font.pixelSize: 13
                font.bold: true
            }
        }

        RowLayout {
            anchors.right: parent.right
            anchors.rightMargin: 10
            anchors.verticalCenter: parent.verticalCenter
            spacing: 4

            WindowButton {
                kind: "min"
                onClicked: window.showMinimized()
            }

            WindowButton {
                kind: window.visibility === Window.Maximized ? "restore" : "max"
                onClicked: window.visibility === Window.Maximized ? window.showNormal() : window.showMaximized()
            }

            WindowButton {
                kind: "close"
                danger: true
                onClicked: window.close()
            }
        }
    }

    MouseArea {
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        width: 16
        height: 16
        cursorShape: Qt.SizeFDiagCursor
        onPressed: window.startSystemResize(Qt.RightEdge | Qt.BottomEdge)
    }

    background: Item {
        Rectangle {
            id: windowCard
            anchors.fill: parent
            anchors.margins: 10
            radius: 20
            gradient: Gradient {
                GradientStop { position: 0.0; color: "#FFF1F7" }
                GradientStop { position: 0.55; color: "#F7F2FF" }
                GradientStop { position: 1.0; color: "#EEF6FF" }
            }
            layer.enabled: true
            layer.effect: MultiEffect {
                shadowEnabled: true
                shadowColor: "#40000000"
                shadowBlur: 0.9
                shadowVerticalOffset: 6
            }
        }
    }

    Component.onCompleted: Qt.callLater(core.readWeChatProcess)

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 24
        anchors.topMargin: 60
        spacing: 12

        ColumnLayout {
            Layout.alignment: Qt.AlignHCenter
            spacing: 4

            Label {
                Layout.alignment: Qt.AlignHCenter
                text: qsTr("WeChatMsgDump")
                font.pixelSize: 28
                font.bold: true
                color: "#4B3B57"
            }

            Label {
                Layout.alignment: Qt.AlignHCenter
                Layout.maximumWidth: 520
                text: qsTr("Detect the running WeChat and prepare for decryption")
                font.pixelSize: 13
                color: "#9C8AA5"
                wrapMode: Text.Wrap
                maximumLineCount: 2
                elide: Text.ElideMiddle
                horizontalAlignment: Text.AlignHCenter
            }
        }

        Rectangle {
            id: environmentCard
            Layout.alignment: Qt.AlignHCenter
            Layout.fillWidth: true
            Layout.maximumWidth: 860
            implicitHeight: environmentLayout.implicitHeight + 48
            radius: 22
            color: "#FFFFFF"
            border.color: "#F6DCE8"
            border.width: 1

            ColumnLayout {
                id: environmentLayout
                x: 24
                y: 24
                width: parent.width - 48
                spacing: 16

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10

                    Label {
                        text: qsTr("WeChat Environment")
                        font.pixelSize: 17
                        font.bold: true
                        color: "#5A4A66"
                    }

                    Rectangle {
                        Layout.preferredWidth: 8
                        Layout.preferredHeight: 8
                        radius: 4
                        color: core.environmentReady ? "#7ED3A8" : "#E7CFE0"
                    }

                    Item {
                        Layout.fillWidth: true
                    }

                    BusyIndicator {
                        running: core.busy
                        visible: core.busy
                        Layout.preferredWidth: 24
                        Layout.preferredHeight: 24
                    }

                    PillButton {
                        Layout.preferredWidth: 104
                        Layout.preferredHeight: 32
                        label: qsTr("Refresh")
                        primary: false
                        enabled: !core.busy
                        fontSize: 13
                        onClicked: core.readWeChatProcess()
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 1
                    color: "#F8E7F0"
                }

                GridLayout {
                    Layout.fillWidth: true
                    columns: 2
                    columnSpacing: 28
                    rowSpacing: 14

                    Label {
                        text: qsTr("Core version")
                        color: "#A593AE"
                        font.pixelSize: 13
                    }
                    Label {
                        text: window.coreVersion
                        font.family: "Consolas"
                        color: "#5A4A66"
                    }

                    Label {
                        text: qsTr("WeChat version")
                        color: "#A593AE"
                        font.pixelSize: 13
                    }
                    Label {
                        text: core.versionText.length > 0 ? core.versionText : qsTr("Not detected")
                        color: "#5A4A66"
                    }

                    Label {
                        text: qsTr("Install path")
                        color: "#A593AE"
                        font.pixelSize: 13
                    }
                    Label {
                        Layout.fillWidth: true
                        text: core.installPath.length > 0 ? core.installPath : qsTr("Not detected")
                        elide: Text.ElideMiddle
                        color: "#5A4A66"
                    }

                    Label {
                        text: qsTr("Data directory")
                        color: "#A593AE"
                        font.pixelSize: 13
                    }
                    Label {
                        Layout.fillWidth: true
                        text: core.dataPath.length > 0 ? core.dataPath : qsTr("Not detected")
                        elide: Text.ElideMiddle
                        color: "#5A4A66"
                    }

                    Label {
                        text: qsTr("wxid")
                        color: "#A593AE"
                        font.pixelSize: 13
                    }
                    Label {
                        text: core.wxid.length > 0 ? core.wxid : qsTr("Not detected")
                        color: "#5A4A66"
                    }

                    Label {
                        text: qsTr("Process ID")
                        color: "#A593AE"
                        font.pixelSize: 13
                    }
                    Label {
                        text: core.processId > 0 ? core.processId : qsTr("Not detected")
                        color: "#5A4A66"
                    }
                }
            }
        }

        RowLayout {
            Layout.alignment: Qt.AlignHCenter
            spacing: 14

            PillButton {
                Layout.preferredWidth: 200
                Layout.preferredHeight: 46
                label: qsTr("Start decryption")
                primary: true
                visible: !window.resultVisible
                enabled: core.environmentReady && !core.busy
                fontSize: 15
                onClicked: window.startDecryptFlow()
            }

            PillButton {
                Layout.preferredWidth: 200
                Layout.preferredHeight: 46
                label: qsTr("Start viewing")
                primary: true
                visible: !core.busy && window.resultVisible && window.resultSuccess
                fontSize: 15
                onClicked: window.openViewer()
            }

            PillButton {
                Layout.preferredWidth: 200
                Layout.preferredHeight: 46
                label: qsTr("Re-decrypt")
                primary: true
                visible: !core.busy && window.resultVisible && !window.resultSuccess
                fontSize: 15
                onClicked: window.startDecryptFlow()
            }

            PillButton {
                Layout.preferredWidth: 110
                Layout.preferredHeight: 46
                label: qsTr("Cancel")
                primary: false
                visible: core.busy
                enabled: core.busy
                fontSize: 14
                onClicked: core.cancelDecrypt()
            }
        }

        RowLayout {
            Layout.alignment: Qt.AlignHCenter
            Layout.fillWidth: true
            Layout.maximumWidth: 420
            visible: core.busy
            spacing: 10

            Item {
                Layout.fillWidth: true
                Layout.preferredHeight: 10

                Rectangle {
                    anchors.fill: parent
                    radius: height / 2
                    color: "#F1E4F6"
                }

                Rectangle {
                    width: parent.width * Math.max(0.02, Math.min(1, core.progress))
                    height: parent.height
                    radius: height / 2
                    gradient: Gradient {
                        GradientStop { position: 0.0; color: "#FF9DC0" }
                        GradientStop { position: 1.0; color: "#B99CFF" }
                    }
                    Behavior on width {
                        NumberAnimation { duration: 180; easing.type: Easing.OutCubic }
                    }
                }
            }

            Label {
                text: Math.round(core.progress * 100) + "%"
                color: "#8B7A95"
                font.pixelSize: 12
            }
        }

        Label {
            Layout.alignment: Qt.AlignHCenter
            Layout.maximumWidth: 520
            visible: core.busy || window.resultVisible
            text: core.busy ? core.stageText : window.resultMessage
            color: core.busy ? "#8B7A95" : (window.resultSuccess ? "#2E7D5B" : "#B23A55")
            font.pixelSize: 13
            wrapMode: Text.Wrap
            maximumLineCount: 2
            elide: Text.ElideRight
            horizontalAlignment: Text.AlignHCenter
        }

        Rectangle {
            Layout.alignment: Qt.AlignHCenter
            Layout.fillWidth: true
            Layout.maximumWidth: 860
            implicitHeight: restartHint.implicitHeight + 24
            visible: !core.busy && !window.resultVisible && (!core.environmentReady || window.needsRestart)
            radius: 14
            color: "#FFF8EC"
            border.color: "#F7D9A8"
            border.width: 1

            Label {
                id: restartHint
                x: 12
                y: 12
                width: parent.width - 24
                wrapMode: Text.WordWrap
                horizontalAlignment: Text.AlignHCenter
                color: "#B07A2A"
                font.pixelSize: 13
                text: core.environmentReady ? qsTr("WeChat 4.x detected. Restart WeChat and stay on the login page; click Start decryption before signing in.") : qsTr("WeChat not detected. Start WeChat 4.x and stay on the login page.")
            }
        }

    }

    CoreClient {
        id: core
        onSucceeded: function (outputPath, done, total) {
            window.resultMessage = qsTr("Decryption succeeded %1/%2").arg(done).arg(total)
            window.resultSuccess = true
            window.resultPath = outputPath
            window.resultVisible = true
        }
        onFailed: function (message) {
            window.resultSuccess = false
            window.resultMessage = message
            window.resultPath = ""
            window.resultVisible = true
        }
    }
}
