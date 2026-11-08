import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import WeChatMsgDump 1.0

ApplicationWindow {
    id: window
    width: 980
    height: 720
    minimumWidth: 860
    minimumHeight: 620
    visible: true
    onClosing: (close) => {
        close.accepted = true
        core.cancelDecrypt()
        Qt.quit()
    }
    title: qsTr("WeChatMsgDump")
    color: "#FFF7FB"
    property string coreVersion: core.version
    property bool needsRestart: core.versionText.startsWith("4.")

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

    background: Rectangle {
        gradient: Gradient {
            GradientStop { position: 0.0; color: "#FFF1F7" }
            GradientStop { position: 0.55; color: "#F7F2FF" }
            GradientStop { position: 1.0; color: "#EEF6FF" }
        }
    }

    Component.onCompleted: Qt.callLater(core.readWeChatProcess)

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 28
        spacing: 16

        ColumnLayout {
            Layout.alignment: Qt.AlignHCenter
            spacing: 4

            Label {
                Layout.alignment: Qt.AlignHCenter
                text: qsTr("WeChatMsgDump")
                font.pixelSize: 30
                font.bold: true
                color: "#4B3B57"
            }

            Label {
                Layout.alignment: Qt.AlignHCenter
                text: qsTr("Detect the running WeChat and prepare for decryption")
                font.pixelSize: 13
                color: "#9C8AA5"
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
                enabled: core.environmentReady && !core.busy
                fontSize: 15
                onClicked: core.startDecrypt()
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

        ProgressBar {
            Layout.alignment: Qt.AlignHCenter
            Layout.fillWidth: true
            Layout.maximumWidth: 860
            visible: core.busy
            value: core.progress
        }

        Label {
            Layout.alignment: Qt.AlignHCenter
            visible: core.busy
            text: core.stageText
            color: "#8B7A95"
            font.pixelSize: 13
        }

        Label {
            Layout.alignment: Qt.AlignHCenter
            Layout.fillWidth: true
            Layout.maximumWidth: 860
            visible: core.outputPath.length > 0
            horizontalAlignment: Text.AlignHCenter
            elide: Text.ElideMiddle
            color: "#7C6A88"
            font.pixelSize: 12
            text: qsTr("Output: ") + core.outputPath
        }

        Rectangle {
            Layout.alignment: Qt.AlignHCenter
            Layout.fillWidth: true
            Layout.maximumWidth: 860
            implicitHeight: restartHint.implicitHeight + 24
            visible: window.needsRestart && core.environmentReady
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
                text: qsTr("WeChat 4.x detected. Restart WeChat, sign in again, then click Start decryption.")
            }
        }

        Rectangle {
            Layout.alignment: Qt.AlignHCenter
            Layout.fillWidth: true
            Layout.maximumWidth: 860
            Layout.fillHeight: true
            radius: 20
            color: "#FFFFFF"
            border.color: "#F1E4F6"
            border.width: 1

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 18
                spacing: 10

                Label {
                    text: qsTr("Event log")
                    font.pixelSize: 14
                    font.bold: true
                    color: "#6B5A76"
                }

                ListView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    model: logModel
                    delegate: Label {
                        text: model.text
                        font.family: "Consolas"
                        font.pixelSize: 12
                        color: "#8B7A95"
                    }
                }
            }
        }
    }

    ListModel {
        id: logModel
    }

    CoreClient {
        id: core
        onEventReceived: function (summary) {
            logModel.append({ text: summary })
        }
    }
}
