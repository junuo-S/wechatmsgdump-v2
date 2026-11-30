import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import WeChatMsgDump 1.0
import "../components"

Item {
    id: page
    property var core
    property var view
    property bool resultVisible: false
    property bool resultSuccess: false
    property string resultMessage: ""
    property string resultPath: ""
    signal openViewer()

    function startDecryptFlow() {
        page.resultVisible = false
        page.resultSuccess = false
        page.resultMessage = ""
        page.resultPath = ""
        page.core.startDecrypt()
    }

    function detectedVisible() {
        return page.view !== null && page.view.detected === true
    }

    function probing() {
        return page.view !== null && page.view.state === "probing"
    }

    function viewError() {
        return page.view !== null && page.view.state === "error" ? page.view.errorText : ""
    }

    Connections {
        target: page.core

        function onSucceeded(outputPath, done, total) {
            page.resultSuccess = true
            page.resultMessage = qsTr("解密完成：%1 / %2").arg(done).arg(total)
            page.resultPath = outputPath
            page.resultVisible = true
            if (page.view)
                page.view.probeExisting(page.core.wxid)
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
        title: qsTr("选择已合并的微信数据库")
        nameFilters: [qsTr("微信数据库 (*.db)"), qsTr("所有文件 (*)")]
        onAccepted: {
            if (page.view)
                page.view.openDatabase(databaseDialog.selectedFile)
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.leftMargin: 4
        anchors.rightMargin: 4
        spacing: 12

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 4

            Text {
                text: qsTr("微信聊天记录工具")
                color: "#4B3B57"
                font.pixelSize: 26
                font.bold: true
            }

            Text {
                text: qsTr("读取本机微信账号，解密数据库并合并为可直接查阅的结果")
                color: "#A593AE"
                font.pixelSize: 12
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: environmentColumn.implicitHeight + 32
            radius: 22
            color: "#FFFFFF"
            border.color: "#F6DCE8"
            border.width: 1

            ColumnLayout {
                id: environmentColumn
                anchors.fill: parent
                anchors.margins: 16
                spacing: 10

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    Text {
                        text: qsTr("当前环境")
                        color: "#4B3B57"
                        font.pixelSize: 14
                        font.bold: true
                        Layout.fillWidth: true
                    }

                    PillButton {
                        implicitWidth: 104
                        implicitHeight: 32
                        fontSize: 12
                        primary: false
                        label: qsTr("刷新状态")
                        enabled: !page.core.busy
                        onClicked: page.core.readWeChatProcess()
                    }
                }

                GridLayout {
                    Layout.fillWidth: true
                    columns: 2
                    columnSpacing: 18
                    rowSpacing: 6

                    Text { text: qsTr("内核版本"); color: "#A593AE"; font.pixelSize: 12 }
                    Text { text: page.core.version.length > 0 ? page.core.version : qsTr("未知"); color: "#5A4A66"; font.pixelSize: 12; Layout.fillWidth: true; elide: Text.ElideRight }

                    Text { text: qsTr("微信版本"); color: "#A593AE"; font.pixelSize: 12 }
                    Text { text: page.core.versionText.length > 0 ? page.core.versionText : qsTr("未检测"); color: "#5A4A66"; font.pixelSize: 12; Layout.fillWidth: true; elide: Text.ElideRight }

                    Text { text: qsTr("安装路径"); color: "#A593AE"; font.pixelSize: 12 }
                    Text { text: page.core.installPath.length > 0 ? page.core.installPath : qsTr("未检测"); color: "#5A4A66"; font.pixelSize: 12; Layout.fillWidth: true; elide: Text.ElideRight }

                    Text { text: qsTr("数据目录"); color: "#A593AE"; font.pixelSize: 12 }
                    Text { text: page.core.dataPath.length > 0 ? page.core.dataPath : qsTr("未检测"); color: "#5A4A66"; font.pixelSize: 12; Layout.fillWidth: true; elide: Text.ElideRight }

                    Text { text: qsTr("账号"); color: "#A593AE"; font.pixelSize: 12 }
                    Text { text: page.core.wxid.length > 0 ? page.core.wxid : qsTr("未登录或未识别"); color: "#5A4A66"; font.pixelSize: 12; Layout.fillWidth: true; elide: Text.ElideRight }

                    Text { text: qsTr("进程号"); color: "#A593AE"; font.pixelSize: 12 }
                    Text { text: page.core.processId > 0 ? String(page.core.processId) : qsTr("未运行"); color: "#5A4A66"; font.pixelSize: 12; Layout.fillWidth: true }
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: viewerCardColumn.implicitHeight + 32
            radius: 22
            color: page.detectedVisible() ? "#FFF7FB" : "#FFFFFF"
            border.color: page.detectedVisible() ? "#F3BFD6" : "#EFE3ED"
            border.width: 1

            ColumnLayout {
                id: viewerCardColumn
                anchors.fill: parent
                anchors.margins: 16
                spacing: 8

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    Text {
                        text: qsTr("查阅已有记录")
                        color: "#4B3B57"
                        font.pixelSize: 14
                        font.bold: true
                        Layout.fillWidth: true
                    }

                    BusyIndicator {
                        visible: page.probing()
                        running: page.probing()
                        implicitWidth: 20
                        implicitHeight: 20
                    }
                }

                Text {
                    visible: page.detectedVisible()
                    Layout.fillWidth: true
                    text: qsTr("已检测到已存在的解密结果")
                    color: "#D4689B"
                    font.pixelSize: 13
                    font.bold: true
                }

                Text {
                    visible: page.detectedVisible()
                    Layout.fillWidth: true
                    text: page.view !== null ? page.view.detectedPath : ""
                    color: "#8B7A95"
                    font.pixelSize: 11
                    elide: Text.ElideMiddle
                }

                Text {
                    visible: page.detectedVisible() && page.view !== null && page.view.detectedSource.length > 0
                    Layout.fillWidth: true
                    text: page.view !== null ? qsTr("来源：%1").arg(page.view.detectedSource) : ""
                    color: "#B0A0B9"
                    font.pixelSize: 11
                }

                Text {
                    visible: !page.detectedVisible() && !page.probing() && page.viewError().length === 0
                    Layout.fillWidth: true
                    text: qsTr("未检测到已解密的合并数据库，请先执行解密，或手动选择数据库文件")
                    color: "#A593AE"
                    font.pixelSize: 12
                    wrapMode: Text.Wrap
                }

                Text {
                    visible: page.probing()
                    Layout.fillWidth: true
                    text: qsTr("正在检查已解密的数据库…")
                    color: "#A593AE"
                    font.pixelSize: 12
                }

                Text {
                    visible: page.viewError().length > 0
                    Layout.fillWidth: true
                    text: page.viewError()
                    color: "#D05A7A"
                    font.pixelSize: 12
                    wrapMode: Text.Wrap
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10

                    PillButton {
                        visible: page.detectedVisible()
                        implicitWidth: 132
                        implicitHeight: 38
                        label: qsTr("开始查阅")
                        onClicked: page.openViewer()
                    }

                    PillButton {
                        implicitWidth: page.detectedVisible() ? 132 : 176
                        implicitHeight: 38
                        primary: !page.detectedVisible()
                        label: qsTr("选择数据库文件")
                        onClicked: databaseDialog.open()
                    }

                    PillButton {
                        implicitWidth: 104
                        implicitHeight: 38
                        primary: false
                        label: qsTr("重新检测")
                        enabled: !page.core.busy
                        onClicked: {
                            if (page.view)
                                page.view.probeExisting(page.core.wxid)
                        }
                    }

                    Item { Layout.fillWidth: true }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 10

            PillButton {
                visible: !page.core.busy
                implicitWidth: 168
                implicitHeight: 44
                label: page.resultSuccess ? qsTr("重新解密") : qsTr("开始解密")
                onClicked: page.startDecryptFlow()
            }

            PillButton {
                visible: page.core.busy
                implicitWidth: 132
                implicitHeight: 44
                primary: false
                label: qsTr("取消解密")
                onClicked: page.core.cancelDecrypt()
            }

            Item { Layout.fillWidth: true }

            Text {
                visible: page.resultVisible && page.resultSuccess
                text: qsTr("解密结果")
                color: "#A593AE"
                font.pixelSize: 11
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            visible: page.core.busy
            spacing: 6

            Rectangle {
                Layout.fillWidth: true
                height: 8
                radius: 4
                color: "#F3E7F2"

                Rectangle {
                    width: parent.width * Math.max(0, Math.min(1, page.core.progress))
                    height: parent.height
                    radius: 4
                    gradient: Gradient {
                        GradientStop { position: 0.0; color: "#FF9DC0" }
                        GradientStop { position: 1.0; color: "#B99CFF" }
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true

                Text {
                    text: page.core.stageText
                    color: "#A593AE"
                    font.pixelSize: 11
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                }

                Text {
                    text: Math.round(page.core.progress * 100) + "%"
                    color: "#B08AA8"
                    font.pixelSize: 11
                }
            }
        }

        Text {
            visible: page.resultVisible
            Layout.fillWidth: true
            text: page.resultMessage
            color: page.resultSuccess ? "#5A4A66" : "#D05A7A"
            font.pixelSize: 12
            wrapMode: Text.Wrap
        }

        Text {
            visible: page.resultVisible && page.resultPath.length > 0
            Layout.fillWidth: true
            text: page.resultPath
            color: "#B0A0B9"
            font.pixelSize: 10
            elide: Text.ElideMiddle
        }

        Item { Layout.fillHeight: true }

        Text {
            Layout.fillWidth: true
            text: qsTr("提示：解密与查阅都在本机完成，程序不会上传任何数据。")
            color: "#BCAEC4"
            font.pixelSize: 10
            wrapMode: Text.Wrap
        }
    }
}
