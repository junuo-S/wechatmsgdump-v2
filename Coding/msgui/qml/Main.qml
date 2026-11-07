import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import WeChatMsgDump 1.0

ApplicationWindow {
    id: window
    width: 960
    height: 640
    visible: true
    title: "WeChatMsgDump"
    property string coreVersion: core.version

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 12

        Label {
            text: "core version: " + window.coreVersion
        }

        Button {
            text: "读取进程"
            onClicked: core.startReadWeChatProcess()
        }

        ListView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: logModel
            delegate: Label {
                text: model.text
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
