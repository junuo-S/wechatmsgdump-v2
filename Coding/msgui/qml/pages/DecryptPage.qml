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
    property bool attempted: false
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
        page.attempted = true
        page.core.startDecrypt()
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
        onAccepted: page.openViewer(databaseDialog.selectedFile)
    }

    Flickable {
        id: scroller
        anchors.fill: parent
        contentHeight: Math.max(scroller.height, column.height + 8)
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

        ColumnLayout {
            id: column
            x: Math.max(0, (scroller.width - width) / 2)
            y: Math.max(0, (scroller.height - column.height) / 2)
            width: Math.min(scroller.width, 700)
            spacing: 10

            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: 2
                spacing: 14

                Rectangle {
                    width: 42
                    height: 42
                    radius: 13
                    gradient: Gradient {
                        GradientStop { position: 0.0; color: "#FFA8C8" }
                        GradientStop { position: 1.0; color: "#B49BFF" }
                    }

                    Row {
                        anchors.centerIn: parent
                        spacing: 3

                        Repeater {
                            model: 3

                            Rectangle {
                                width: 5
                                height: 5
                                radius: 3
                                color: "#FFFFFF"
                                opacity: 0.92
                            }
                        }
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 3

                    Text {
                        Layout.fillWidth: true
                        text: qsTr("微信聊天记录工具")
                        color: "#43344F"
                        font.pixelSize: 20
                        font.bold: true
                        elide: Text.ElideRight
                    }

                    Text {
                        Layout.fillWidth: true
                        text: qsTr("读取本机微信账号，解密数据库并合并为可直接查阅的结果")
                        color: "#A593AE"
                        font.pixelSize: 12
                        elide: Text.ElideRight
                    }
                }

                RowLayout {
                    spacing: 6
                    Layout.alignment: Qt.AlignTop

                    Rectangle {
                        implicitWidth: 66
                        implicitHeight: 20
                        radius: 10
                        color: "#FFF2F8"
                        border.color: "#F6DCE8"

                        Text {
                            anchors.centerIn: parent
                            text: qsTr("本机运行")
                            color: "#C86496"
                            font.pixelSize: 10
                        }
                    }

                    Rectangle {
                        implicitWidth: 66
                        implicitHeight: 20
                        radius: 10
                        color: "#F3F1FB"
                        border.color: "#E4DFF4"

                        Text {
                            anchors.centerIn: parent
                            text: qsTr("只读查阅")
                            color: "#8B7DC0"
                            font.pixelSize: 10
                        }
                    }
                }
            }

            Rectangle {
                id: environmentCard
                Layout.fillWidth: true
                Layout.preferredHeight: environmentColumn.implicitHeight + 28
                radius: 18
                color: "#FFFFFF"
                border.color: "#F3E4EE"
                border.width: 1

                ColumnLayout {
                    id: environmentColumn
                    anchors.fill: parent
                    anchors.margins: 14
                    spacing: 10

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8

                        Rectangle {
                            width: 8
                            height: 8
                            radius: 4
                            color: page.core.wxid.length > 0 ? "#7CC79A" : "#D8C9D9"
                        }

                        Text {
                            Layout.fillWidth: true
                            text: qsTr("当前环境")
                            color: "#43344F"
                            font.pixelSize: 13
                            font.bold: true
                        }

                        Text {
                            text: page.core.busy ? qsTr("读取中…") : qsTr("刷新状态")
                            color: page.core.busy ? "#C0B2C9" : "#C86496"
                            font.pixelSize: 11

                            MouseArea {
                                anchors.fill: parent
                                anchors.margins: -6
                                cursorShape: Qt.PointingHandCursor
                                enabled: !page.core.busy
                                onClicked: page.core.readWeChatProcess()
                            }
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 1
                        color: "#F7EDF3"
                    }

                    GridLayout {
                        Layout.fillWidth: true
                        columns: 2
                        columnSpacing: 12
                        rowSpacing: 7

                        Text { text: qsTr("内核版本"); color: "#A593AE"; font.pixelSize: 11; Layout.preferredWidth: 64 }
                        Text { text: page.core.version.length > 0 ? page.core.version : qsTr("未知"); color: "#5A4A66"; font.pixelSize: 12; Layout.fillWidth: true; elide: Text.ElideRight }

                        Text { text: qsTr("微信版本"); color: "#A593AE"; font.pixelSize: 11; Layout.preferredWidth: 64 }
                        Text { text: page.core.versionText.length > 0 ? page.core.versionText : qsTr("未检测"); color: "#5A4A66"; font.pixelSize: 12; Layout.fillWidth: true; elide: Text.ElideRight }

                        Text { text: qsTr("安装路径"); color: "#A593AE"; font.pixelSize: 11; Layout.preferredWidth: 64 }
                        Text { text: page.core.installPath.length > 0 ? page.core.installPath : qsTr("未检测"); color: "#5A4A66"; font.pixelSize: 12; Layout.fillWidth: true; elide: Text.ElideMiddle }

                        Text { text: qsTr("数据目录"); color: "#A593AE"; font.pixelSize: 11; Layout.preferredWidth: 64 }
                        Text { text: page.core.dataPath.length > 0 ? page.core.dataPath : qsTr("未检测"); color: "#5A4A66"; font.pixelSize: 12; Layout.fillWidth: true; elide: Text.ElideMiddle }

                        Text { text: qsTr("账号"); color: "#A593AE"; font.pixelSize: 11; Layout.preferredWidth: 64 }
                        Text { text: page.core.wxid.length > 0 ? page.core.wxid : qsTr("未登录或未识别"); color: "#5A4A66"; font.pixelSize: 12; Layout.fillWidth: true; elide: Text.ElideRight }

                        Text { text: qsTr("进程号"); color: "#A593AE"; font.pixelSize: 11; Layout.preferredWidth: 64 }
                        Text { text: page.core.processId > 0 ? String(page.core.processId) : qsTr("未运行"); color: "#5A4A66"; font.pixelSize: 12; Layout.fillWidth: true }
                    }
                }
            }

            Rectangle {
                id: viewerCard
                Layout.fillWidth: true
                Layout.preferredHeight: viewerColumn.implicitHeight + 28
                radius: 18
                color: page.detected ? "#FFFBFD" : "#FFFFFF"
                border.color: page.detected ? "#F3C6DB" : "#F3E4EE"
                border.width: 1

                Rectangle {
                    width: 3
                    height: parent.height - 28
                    radius: 2
                    anchors.left: parent.left
                    anchors.leftMargin: 10
                    anchors.verticalCenter: parent.verticalCenter
                    visible: page.detected
                    gradient: Gradient {
                        GradientStop { position: 0.0; color: "#FF9DC0" }
                        GradientStop { position: 1.0; color: "#B99CFF" }
                    }
                }

                ColumnLayout {
                    id: viewerColumn
                    anchors.fill: parent
                    anchors.leftMargin: page.detected ? 24 : 14
                    anchors.rightMargin: 14
                    anchors.topMargin: 14
                    anchors.bottomMargin: 14
                    spacing: 7

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8

                        Text {
                            Layout.fillWidth: true
                            text: qsTr("查阅已有记录")
                            color: "#43344F"
                            font.pixelSize: 13
                            font.bold: true
                        }

                        Rectangle {
                            implicitWidth: page.detected ? 54 : 60
                            implicitHeight: 19
                            radius: 9
                            color: page.detected ? "#FFF0F6" : "#F4F2F6"

                            Text {
                                anchors.centerIn: parent
                                text: page.probing ? qsTr("检测中") : (page.detected ? qsTr("已就绪") : qsTr("未检测"))
                                color: page.detected ? "#C86496" : "#A79BAF"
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

                    Text {
                        visible: page.detected
                        Layout.fillWidth: true
                        text: qsTr("已检测到已存在的解密结果")
                        color: "#C4578C"
                        font.pixelSize: 12
                        font.bold: true
                    }

                    Rectangle {
                        visible: page.detected
                        Layout.fillWidth: true
                        Layout.preferredHeight: 26
                        radius: 8
                        color: "#FBF3F8"

                        Text {
                            anchors.fill: parent
                            anchors.leftMargin: 8
                            anchors.rightMargin: 8
                            verticalAlignment: Text.AlignVCenter
                            text: page.detectedPath
                            color: "#8B7A95"
                            font.pixelSize: 10
                            elide: Text.ElideMiddle
                        }
                    }

                    Text {
                        visible: page.detected && page.view !== null && page.view.detectedSource.length > 0
                        Layout.fillWidth: true
                        text: page.view !== null ? qsTr("来源：%1").arg(page.view.detectedSource) : ""
                        color: "#B9A9C2"
                        font.pixelSize: 10
                    }

                    Text {
                        visible: !page.detected && !page.probing && page.viewError.length === 0
                        Layout.fillWidth: true
                        text: qsTr("未检测到已解密的合并数据库，请先执行解密，或手动选择数据库文件")
                        color: "#A593AE"
                        font.pixelSize: 11
                        wrapMode: Text.Wrap
                    }

                    Text {
                        visible: page.probing
                        Layout.fillWidth: true
                        text: qsTr("正在检查已解密的数据库…")
                        color: "#A593AE"
                        font.pixelSize: 11
                    }

                    Text {
                        visible: page.viewError.length > 0
                        Layout.fillWidth: true
                        text: page.viewError
                        color: "#D05A7A"
                        font.pixelSize: 11
                        wrapMode: Text.Wrap
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Layout.topMargin: 3
                        spacing: 10

                        PillButton {
                            visible: page.detected
                            implicitWidth: 126
                            implicitHeight: 36
                            fontSize: 12
                            label: qsTr("开始查阅")
                            onClicked: page.openViewer(page.detectedPath)
                        }

                        PillButton {
                            implicitWidth: page.detected ? 134 : 150
                            implicitHeight: 36
                            fontSize: 12
                            primary: !page.detected
                            label: qsTr("选择数据库文件")
                            onClicked: databaseDialog.open()
                        }

                        Text {
                            text: qsTr("重新检测")
                            color: page.core.busy ? "#C8BBD0" : "#A593AE"
                            font.pixelSize: 11

                            MouseArea {
                                anchors.fill: parent
                                anchors.margins: -6
                                cursorShape: Qt.PointingHandCursor
                                enabled: !page.core.busy
                                onClicked: {
                                    if (page.view)
                                        page.view.probeExisting(page.core.wxid)
                                }
                            }
                        }

                        Item { Layout.fillWidth: true }
                    }
                }
            }

Rectangle {
                id: decryptCard
                Layout.fillWidth: true
                Layout.preferredHeight: decryptRow.implicitHeight + 32
                radius: 18
                color: "#FFFFFF"
                border.color: "#F3E4EE"
                border.width: 1

                RowLayout {
                    id: decryptRow
                    anchors.fill: parent
                    anchors.margins: 16
                    spacing: 18

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 7

                        RowLayout {
                            spacing: 7

                            Rectangle {
                                width: 15
                                height: 15
                                radius: 5
                                gradient: Gradient {
                                    GradientStop { position: 0.0; color: "#FFA8C8" }
                                    GradientStop { position: 1.0; color: "#B49BFF" }
                                }
                            }

                            Text {
                                text: qsTr("解密数据")
                                color: "#43344F"
                                font.pixelSize: 13
                                font.bold: true
                            }
                        }

                        Text {
                            Layout.fillWidth: true
                            text: qsTr("从运行中的微信读取密钥，解密数据库并合并为可查阅的结果。解密与查阅都在本机完成。")
                            color: "#A593AE"
                            font.pixelSize: 11
                            wrapMode: Text.Wrap
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            visible: page.core.busy
                            spacing: 5

                            Rectangle {
                                Layout.fillWidth: true
                                height: 7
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
                                    font.pixelSize: 10
                                    Layout.fillWidth: true
                                    elide: Text.ElideRight
                                }

                                Text {
                                    text: Math.round(page.core.progress * 100) + "%"
                                    color: "#B08AA8"
                                    font.pixelSize: 10
                                }
                            }
                        }

                        Text {
                            visible: page.attempted && page.resultVisible
                            Layout.fillWidth: true
                            text: page.resultMessage
                            color: page.resultSuccess ? "#5A4A66" : "#D05A7A"
                            font.pixelSize: 11
                            wrapMode: Text.Wrap
                        }

                        Text {
                            visible: page.attempted && page.resultVisible && page.resultPath.length > 0
                            Layout.fillWidth: true
                            text: page.resultPath
                            color: "#B9A9C2"
                            font.pixelSize: 10
                            elide: Text.ElideMiddle
                        }
                    }

                    ColumnLayout {
                        Layout.alignment: Qt.AlignVCenter
                        spacing: 6

                        PillButton {
                            visible: !page.core.busy
                            implicitWidth: 152
                            implicitHeight: 42
                            fontSize: 12
                            label: page.hasResult ? qsTr("重新解密") : qsTr("开始解密")
                            onClicked: page.startDecryptFlow()
                        }

                        PillButton {
                            visible: page.core.busy
                            implicitWidth: 132
                            implicitHeight: 42
                            fontSize: 12
                            primary: false
                            label: qsTr("取消解密")
                            onClicked: page.core.cancelDecrypt()
                        }

                        Text {
                            visible: !page.core.busy && !page.hasResult
                            Layout.alignment: Qt.AlignHCenter
                            text: qsTr("需要微信保持登录")
                            color: "#C4B6CC"
                            font.pixelSize: 9
                        }
                    }
                }
            }

            Text {
                Layout.fillWidth: true
                Layout.topMargin: 2
                horizontalAlignment: Text.AlignHCenter
                text: qsTr("提示：解密与查阅都在本机完成，程序不会上传任何数据。")
                color: "#C4B6CC"
                font.pixelSize: 10
            }

            Item {
                Layout.fillWidth: true
                Layout.preferredHeight: 6
            }
        }
    }
}
