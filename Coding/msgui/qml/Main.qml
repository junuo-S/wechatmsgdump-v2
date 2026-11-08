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
    title: qsTr("WeChatMsgDump")
    color: "#FFF7FB"
    property string coreVersion: core.version
    property bool needsRestart: core.versionText.startsWith("4.")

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

                    Button {
                        id: refreshButton
                        text: qsTr("Refresh")
                        enabled: !core.busy
                        hoverEnabled: true
                        focusPolicy: Qt.NoFocus
                        flat: true
                        Layout.preferredHeight: 32
                        Layout.preferredWidth: 104
                        leftPadding: 0
                        rightPadding: 0
                        topPadding: 0
                        bottomPadding: 0
                        onClicked: core.readWeChatProcess()

                        background: Rectangle {
                            radius: height / 2
                            antialiasing: true
                            color: refreshButton.hovered ? "#FFEFF6" : "#FFFFFF"
                            border.color: "#F3BFD6"
                            border.width: 1
                        }

                        contentItem: Text {
                            text: refreshButton.text
                            color: "#D4689B"
                            font.pixelSize: 13
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }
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

        Button {
            id: decryptButton
            Layout.alignment: Qt.AlignHCenter
            text: qsTr("Start decryption")
            enabled: core.environmentReady && !core.busy
            hoverEnabled: true
            focusPolicy: Qt.NoFocus
            flat: true
            Layout.preferredWidth: 200
            Layout.preferredHeight: 46
            leftPadding: 0
            rightPadding: 0
            topPadding: 0
            bottomPadding: 0
            onClicked: core.startDecrypt()

            background: Rectangle {
                radius: height / 2
                antialiasing: true
                gradient: Gradient {
                    GradientStop { position: 0.0; color: decryptButton.enabled ? (decryptButton.hovered ? "#FF8DB5" : "#FF9DC0") : "#EADDE7" }
                    GradientStop { position: 1.0; color: decryptButton.enabled ? (decryptButton.hovered ? "#A98CFF" : "#B99CFF") : "#EADDE7" }
                }
            }

            contentItem: Text {
                text: decryptButton.text
                color: decryptButton.enabled ? "#FFFFFF" : "#B9A8B4"
                font.pixelSize: 15
                font.bold: true
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
            }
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


