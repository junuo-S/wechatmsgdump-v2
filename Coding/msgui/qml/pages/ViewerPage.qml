import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import WeChatMsgDump 1.0
import "../components"

Item {
    id: page
    property var view
    property string mode: "conversations"
    property bool detailOpen: false
    property bool searchOpen: false
    property string filter: "all"
    property string query: ""
    property string searchKeyword: ""
    property bool searchScopeAll: false
    signal back()

    readonly property bool hasSelection: view !== null && view.currentTalker.length > 0
    readonly property var shownConversations: buildConversations(view !== null ? view.conversations : [], filter, query)
    readonly property var shownContacts: buildContacts(view !== null ? view.contacts : [], query)

    function kindLabel(kind) {
        if (kind === 2)
            return qsTr("群聊")
        if (kind === 3)
            return qsTr("公众号")
        if (kind === 4)
            return qsTr("企业")
        if (kind === 5)
            return qsTr("系统")
        if (kind === 1)
            return qsTr("好友")
        return qsTr("会话")
    }

    function buildConversations(source, currentFilter, needle) {
        var result = []
        var text = needle.toLowerCase()
        for (var i = 0; i < source.length; ++i) {
            var item = source[i]
            if (currentFilter === "group" && item.kind !== 2)
                continue
            if (currentFilter === "official" && item.kind !== 3 && item.kind !== 4)
                continue
            if (text.length > 0) {
                var name = (item.name || "").toLowerCase()
                var talker = (item.talker || "").toLowerCase()
                var preview = (item.preview || "").toLowerCase()
                if (name.indexOf(text) < 0 && talker.indexOf(text) < 0 && preview.indexOf(text) < 0)
                    continue
            }
            result.push(item)
        }
        return result
    }

    function buildContacts(source, needle) {
        var result = []
        var text = needle.toLowerCase()
        for (var i = 0; i < source.length; ++i) {
            var item = source[i]
            if (text.length > 0) {
                var name = (item.name || "").toLowerCase()
                var userName = (item.userName || "").toLowerCase()
                if (name.indexOf(text) < 0 && userName.indexOf(text) < 0)
                    continue
            }
            result.push(item)
        }
        return result
    }

    function copyText(value) {
        if (value === undefined || value === null || value.length === 0)
            return
        clip.text = value
        clip.selectAll()
        clip.copy()
    }

    function openConversation(talker) {
        page.searchOpen = false
        page.detailOpen = false
        page.view.selectConversation(talker)
    }

    function searchFromOutside(keyword) {
        page.globalSearch(keyword)
    }

    function globalSearch(keyword) {
        page.searchScopeAll = true
        page.searchKeyword = keyword
        page.searchOpen = true
        page.runSearch()
    }

    function runSearch() {
        page.searchOpen = true
        if (page.searchKeyword.length === 0)
            return
        var scope = page.searchScopeAll ? "" : page.view.currentTalker
        if (scope.length === 0 && !page.searchScopeAll)
            return
        page.view.search(page.searchKeyword, scope)
    }

    property real highlightLocalId: 0

    Timer {
        id: highlightTimer
        interval: 1800
        repeat: false
        onTriggered: page.highlightLocalId = 0
    }

    TextEdit {
        id: clip
        visible: false
    }

    Connections {
        target: page.view

        function onMessagesChanged() {
            if (page.view !== null && page.view.focusLocalId > 0) {
                var target = page.view.focusLocalId
                for (var index = 0; index < page.view.messages.length; ++index) {
                    if (page.view.messages[index].localId === target) {
                        messageList.positionViewAtIndex(index, ListView.Center)
                        page.highlightLocalId = target
                        highlightTimer.restart()
                        return
                    }
                }
            }
            page.highlightLocalId = 0
            messageList.positionViewAtEnd()
        }

        function onMessagesPrepended(count) {
            if (count > 0)
                messageList.positionViewAtIndex(count, ListView.Beginning)
        }

        function onConversationChanged() {
            page.detailOpen = false
        }
    }

    Rectangle {
        anchors.fill: parent
        color: "#FFFFFF"
        topLeftRadius: 0
        topRightRadius: 0
        bottomLeftRadius: 18
        bottomRightRadius: 18
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        Rectangle {
            Layout.fillHeight: true
            Layout.preferredWidth: 64
            color: "#FBF6FA"
            bottomLeftRadius: 18

            ColumnLayout {
                anchors.fill: parent
                anchors.topMargin: 14
                anchors.bottomMargin: 14
                spacing: 8

                Item {
                    Layout.preferredWidth: 64
                    Layout.preferredHeight: 52

                    Rectangle {
                        anchors.centerIn: parent
                        width: 40
                        height: 40
                        radius: 12
                        color: page.mode === "conversations" ? "#FFE4EF" : "transparent"

                        Item {
                            anchors.centerIn: parent
                            width: 20
                            height: 18

                            Rectangle {
                                width: 20
                                height: 14
                                radius: 5
                                color: page.mode === "conversations" ? "#C2568A" : "#BFAECB"
                            }

                            Rectangle {
                                x: 4
                                y: 12
                                width: 6
                                height: 6
                                rotation: 45
                                color: page.mode === "conversations" ? "#C2568A" : "#BFAECB"
                            }
                        }
                    }

                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: page.mode = "conversations"
                    }
                }

                Item {
                    Layout.preferredWidth: 64
                    Layout.preferredHeight: 52

                    Rectangle {
                        anchors.centerIn: parent
                        width: 40
                        height: 40
                        radius: 12
                        color: page.mode === "contacts" ? "#FFE4EF" : "transparent"

                        Item {
                            anchors.centerIn: parent
                            width: 22
                            height: 18

                            Rectangle {
                                x: 0
                                y: 2
                                width: 9
                                height: 9
                                radius: 4.5
                                color: page.mode === "contacts" ? "#C2568A" : "#BFAECB"
                            }

                            Rectangle {
                                x: 11
                                y: 2
                                width: 8
                                height: 8
                                radius: 4
                                color: page.mode === "contacts" ? "#D97FA8" : "#CBBDD5"
                            }

                            Rectangle {
                                x: 0
                                y: 12
                                width: 22
                                height: 6
                                radius: 3
                                color: page.mode === "contacts" ? "#C2568A" : "#BFAECB"
                            }
                        }
                    }

                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: page.mode = "contacts"
                    }
                }

                Item { Layout.fillHeight: true }

                Item {
                    Layout.preferredWidth: 64
                    Layout.preferredHeight: 44

                    Text {
                        anchors.centerIn: parent
                        text: "←"
                        color: "#A593AE"
                        font.pixelSize: 20
                    }

                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: page.back()
                    }
                }
            }
        }

        Rectangle {
            Layout.fillHeight: true
            Layout.preferredWidth: 300
            color: "#FDFAFD"

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 12
                spacing: 8

                RowLayout {
                    Layout.fillWidth: true

                    Text {
                        text: page.mode === "conversations" ? qsTr("会话") : qsTr("联系人")
                        color: "#4B3B57"
                        font.pixelSize: 15
                        font.bold: true
                        Layout.fillWidth: true
                    }

                    Text {
                        text: page.mode === "conversations" ? String(page.shownConversations.length) : String(page.shownContacts.length)
                        color: "#B0A0B9"
                        font.pixelSize: 11
                    }
                }

                TextField {
                    id: listFilter
                    Layout.fillWidth: true
                    placeholderText: page.mode === "conversations" ? qsTr("筛选会话，回车搜索全部聊天") : qsTr("筛选联系人")
                    color: "#5A4A66"
                    font.pixelSize: 12
                    selectByMouse: true
                    leftPadding: 10
                    topPadding: 6
                    bottomPadding: 6
                    background: Rectangle {
                        radius: 10
                        color: "#FFFFFF"
                        border.color: "#EFE3ED"
                    }
                    onTextChanged: page.query = text
                    onAccepted: page.globalSearch(text)
                }

                RowLayout {
                    Layout.fillWidth: true
                    visible: page.mode === "conversations"
                    spacing: 6

                    Repeater {
                        model: [
                            { key: "all", label: qsTr("全部") },
                            { key: "group", label: qsTr("群聊") },
                            { key: "official", label: qsTr("公众号") }
                        ]

                        delegate: Rectangle {
                            required property var modelData
                            implicitWidth: chipLabel.implicitWidth + 16
                            implicitHeight: 24
                            radius: 12
                            color: page.filter === modelData.key ? "#FFE4EF" : "#F5EEF4"
                            border.color: page.filter === modelData.key ? "#F3BFD6" : "#EFE3ED"

                            Text {
                                id: chipLabel
                                anchors.centerIn: parent
                                text: modelData.label
                                color: page.filter === modelData.key ? "#C2568A" : "#9C8AA5"
                                font.pixelSize: 11
                            }

                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: page.filter = modelData.key
                            }
                        }
                    }

                    Item { Layout.fillWidth: true }
                }

                ListView {
                    id: sidebarList
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: 2
                    visible: page.mode === "conversations"
                    model: page.shownConversations
                    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                    delegate: Rectangle {
                        required property var modelData
                        width: sidebarList.width
                        height: 64
                        radius: 12
                        color: {
                            if (page.view.currentTalker === modelData.talker)
                                return "#FFE9F2"
                            return conversationArea.containsMouse ? "#FBF1F7" : "transparent"
                        }

                        Avatar {
                            id: rowAvatar
                            anchors.left: parent.left
                            anchors.leftMargin: 8
                            anchors.verticalCenter: parent.verticalCenter
                            diameter: 38
                            displayName: modelData.name
                            userName: modelData.talker
                            view: page.view
                        }

                        Text {
                            id: rowName
                            anchors.left: rowAvatar.right
                            anchors.leftMargin: 10
                            anchors.top: parent.top
                            anchors.topMargin: 10
                            anchors.right: rowTime.left
                            anchors.rightMargin: 8
                            text: modelData.name
                            color: "#4B3B57"
                            font.pixelSize: 13
                            font.bold: true
                            elide: Text.ElideRight
                            maximumLineCount: 1
                        }

                        Text {
                            id: rowTime
                            anchors.right: parent.right
                            anchors.rightMargin: 10
                            anchors.top: parent.top
                            anchors.topMargin: 11
                            text: modelData.timeText
                            color: "#BDAEC6"
                            font.pixelSize: 10
                        }

                        Text {
                            anchors.left: rowAvatar.right
                            anchors.leftMargin: 10
                            anchors.right: parent.right
                            anchors.rightMargin: 74
                            anchors.top: rowName.bottom
                            anchors.topMargin: 3
                            text: modelData.preview
                            color: "#A593AE"
                            font.pixelSize: 11
                            elide: Text.ElideRight
                            maximumLineCount: 1
                        }

                        Text {
                            anchors.right: parent.right
                            anchors.rightMargin: 10
                            anchors.bottom: parent.bottom
                            anchors.bottomMargin: 10
                            text: modelData.messageCount > 0 ? qsTr("%1 条").arg(modelData.messageCount) : ""
                            color: "#BDAEC6"
                            font.pixelSize: 10
                        }

                        MouseArea {
                            id: conversationArea
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: page.openConversation(modelData.talker)
                        }
                    }
                }

                ListView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: 2
                    visible: page.mode === "contacts"
                    model: page.shownContacts
                    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                    delegate: Rectangle {
                        required property var modelData
                        width: sidebarList.width
                        height: 54
                        radius: 10
                        color: contactArea.containsMouse ? "#FBF1F7" : "transparent"

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 8
                            anchors.rightMargin: 10
                            spacing: 10

                            Avatar {
                                diameter: 34
                                displayName: modelData.name
                                userName: modelData.userName
                                view: page.view
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2

                                Text {
                                    Layout.fillWidth: true
                                    text: modelData.name
                                    color: "#4B3B57"
                                    font.pixelSize: 13
                                    elide: Text.ElideRight
                                }

                                Text {
                                    Layout.fillWidth: true
                                    text: modelData.remark.length > 0 ? qsTr("备注：%1").arg(modelData.remark) : modelData.userName
                                    color: "#B0A0B9"
                                    font.pixelSize: 10
                                    elide: Text.ElideRight
                                }
                            }

                            Text {
                                text: page.kindLabel(modelData.kind)
                                color: "#C2B4CB"
                                font.pixelSize: 10
                            }
                        }

                        MouseArea {
                            id: contactArea
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                page.view.selectConversation(modelData.userName)
                                page.mode = "conversations"
                            }
                        }
                    }
                }
            }
        }

        Rectangle {
            Layout.fillHeight: true
            Layout.fillWidth: true
            color: "#FFFFFF"

            ColumnLayout {
                anchors.fill: parent
                spacing: 0

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 58
                    color: "#FFFFFF"
                    border.color: "#F5EBF2"
                    border.width: 0

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 16
                        anchors.rightMargin: 12
                        spacing: 10

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 2

                            Text {
                                Layout.fillWidth: true
                                text: page.hasSelection ? page.view.currentTitle : (page.view !== null && page.view.state === "opening" ? qsTr("正在打开数据库…") : (page.view !== null && page.view.state === "error" ? qsTr("无法打开数据库") : qsTr("选择左侧会话开始查阅")))
                                color: "#4B3B57"
                                font.pixelSize: 15
                                font.bold: true
                                elide: Text.ElideRight
                            }

                            Text {
                                Layout.fillWidth: true
                                text: page.hasSelection ? qsTr("%1 · %2 条消息").arg(page.kindLabel(page.view.currentKind)).arg(page.view.messageCount) : ""
                                color: "#B0A0B9"
                                font.pixelSize: 10
                            }
                        }

                        PillButton {
                            visible: page.hasSelection
                            implicitWidth: 76
                            implicitHeight: 30
                            fontSize: 11
                            primary: false
                            label: page.searchOpen ? qsTr("收起") : qsTr("搜索")
                            onClicked: {
                                if (page.searchOpen) {
                                    page.searchOpen = false
                                    page.view.clearSearch()
                                    return
                                }
                                page.searchScopeAll = false
                                page.searchKeyword = searchField.text
                                page.searchOpen = true
                            }
                        }

                        PillButton {
                            visible: page.hasSelection
                            implicitWidth: 76
                            implicitHeight: 30
                            fontSize: 11
                            primary: false
                            label: page.detailOpen ? qsTr("收起详情") : qsTr("详情")
                            onClicked: {
                                page.detailOpen = !page.detailOpen
                                if (page.detailOpen && page.view.currentKind === 2)
                                    page.view.loadMembers(page.view.currentTalker)
                            }
                        }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: visible ? 96 : 0
                    visible: page.searchOpen && !page.searchScopeAll
                    color: "#FDF8FB"

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 10
                        spacing: 6

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8

                            TextField {
                                id: searchField
                                Layout.fillWidth: true
                                placeholderText: qsTr("搜索本聊天记录（仅匹配未压缩的文本）")
                                color: "#5A4A66"
                                font.pixelSize: 12
                                leftPadding: 10
                                topPadding: 5
                                bottomPadding: 5
                                selectByMouse: true
                                background: Rectangle {
                                    radius: 10
                                    color: "#FFFFFF"
                                    border.color: "#EFE3ED"
                                }
                                onAccepted: {
                                    page.searchKeyword = text
                                    page.runSearch()
                                }
                            }

                            Rectangle {
                                implicitWidth: 92
                                implicitHeight: 28
                                radius: 14
                                color: "#F2E9F5"

                                Text {
                                    anchors.centerIn: parent
                                    text: page.searchScopeAll ? qsTr("全部聊天记录") : qsTr("当前聊天")
                                    color: "#8B7A95"
                                    font.pixelSize: 11
                                }
                            }

                            PillButton {
                                implicitWidth: 72
                                implicitHeight: 28
                                fontSize: 11
                                label: qsTr("搜索")
                                enabled: searchField.text.length > 0
                                onClicked: {
                                    page.searchKeyword = searchField.text
                                    page.runSearch()
                                }
                            }
                        }

                        Text {
                            Layout.fillWidth: true
                            text: page.view.searching ? qsTr("正在搜索…") : (page.view.searchResults.length > 0 ? qsTr("%1 条结果").arg(page.view.searchResults.length) : qsTr("输入关键词后回车开始搜索"))
                            color: "#B0A0B9"
                            font.pixelSize: 10
                        }
                    }
                }

                Item {
                    id: messageArea
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    visible: page.hasSelection

                    ListView {
                        id: messageList
                        anchors.fill: parent
                        clip: true
                        spacing: 10
                        model: page.view !== null ? page.view.messages : []
                        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
                        topMargin: 10
                        bottomMargin: 10

                        header: Item {
                            width: messageList.width
                            height: page.view !== null && page.view.hasOlder ? 44 : 0

                            PillButton {
                                anchors.centerIn: parent
                                implicitWidth: 110
                                implicitHeight: 26
                                fontSize: 11
                                primary: false
                                label: qsTr("加载更早消息")
                                enabled: page.view !== null && !page.view.loading
                                onClicked: page.view.loadOlder()
                            }
                        }

                        delegate: MessageBubble {
                            required property int index
                            required property var modelData
                            width: messageList.width - 56
                            x: 28
                            view: page.view
                            message: modelData
                            avatarRevision: page.view !== null ? page.view.avatarRevision : 0
                            maxBubbleWidth: Math.max(200, messageList.width * 0.62)
                            highlighted: page.highlightLocalId > 0 && modelData.localId === page.highlightLocalId
                            showDay: index === 0 || (messageList.model[index - 1] !== undefined && messageList.model[index - 1].dayText !== modelData.dayText)
                        }
                    }
                Loader {
                    anchors.fill: parent
                    active: page.searchOpen && page.view !== null
                    visible: active
                    z: 3

                    sourceComponent: Rectangle {
                        color: "#FAFFFFFF"
                        radius: 14
                        border.color: "#F2E4EC"

                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 12
                            spacing: 8

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8

                                Text {
                                    Layout.fillWidth: true
                                    text: page.view.searching ? qsTr("正在搜索…") : qsTr("搜索结果 · %1 条 · %2").arg(page.view.searchResults.length).arg(page.searchScopeAll ? qsTr("全部聊天记录") : qsTr("当前聊天"))
                                    color: "#4B3B57"
                                    font.pixelSize: 13
                                    font.bold: true
                                }

                                PillButton {
                                    implicitWidth: 78
                                    implicitHeight: 28
                                    fontSize: 11
                                    primary: false
                                    label: qsTr("关闭")
                                    onClicked: {
                                        page.searchOpen = false
                                        page.view.clearSearch()
                                    }
                                }
                            }

                            BusyIndicator {
                                Layout.alignment: Qt.AlignHCenter
                                running: page.view.searching
                                visible: page.view.searching
                                implicitWidth: 28
                                implicitHeight: 28
                            }

                            Text {
                                Layout.fillWidth: true
                                Layout.alignment: Qt.AlignHCenter
                                visible: !page.view.searching && page.view.searchResults.length === 0
                                text: qsTr("没有找到匹配的消息，换个关键词试试")
                                color: "#A593AE"
                                font.pixelSize: 12
                                horizontalAlignment: Text.AlignHCenter
                            }

                            ListView {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                visible: page.view.searchResults.length > 0
                                clip: true
                                model: page.view.searchResults
                                spacing: 4
                                ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                                delegate: Rectangle {
                                    required property var modelData
                                    width: ListView.view.width
                                    height: 54
                                    radius: 10
                                    color: resultArea.containsMouse ? "#FFF0F6" : "#FFFFFF"
                                    border.color: "#F3E4EE"

                                    ColumnLayout {
                                        anchors.fill: parent
                                        anchors.margins: 8
                                        spacing: 2

                                        Text {
                                            Layout.fillWidth: true
                                            text: modelData.conversationName + " · " + modelData.fullTime
                                            color: "#B089A8"
                                            font.pixelSize: 10
                                            elide: Text.ElideRight
                                        }

                                        Text {
                                            Layout.fillWidth: true
                                            text: modelData.preview
                                            color: "#5A4A66"
                                            font.pixelSize: 12
                                            elide: Text.ElideRight
                                        }
                                    }

                                    MouseArea {
                                        id: resultArea
                                        anchors.fill: parent
                                        hoverEnabled: true
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: {
                                            page.view.selectConversation(modelData.talker)
                                            page.view.loadAround(modelData.createTime, modelData.localId)
                                            page.searchOpen = false
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
                }

                Item {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    visible: !page.hasSelection

                    ColumnLayout {
                        anchors.centerIn: parent
                        spacing: 10
                        visible: page.view !== null && page.view.state === "opening"

                        BusyIndicator {
                            Layout.alignment: Qt.AlignHCenter
                            running: true
                            implicitWidth: 30
                            implicitHeight: 30
                        }

                        Text {
                            Layout.alignment: Qt.AlignHCenter
                            text: qsTr("正在打开数据库…")
                            color: "#8B7A95"
                            font.pixelSize: 12
                        }

                        Text {
                            Layout.alignment: Qt.AlignHCenter
                            text: qsTr("首次打开较大的合并库需要几秒钟")
                            color: "#C0B2C9"
                            font.pixelSize: 10
                        }
                    }

                    ColumnLayout {
                        anchors.centerIn: parent
                        width: Math.min(parent.width - 60, 360)
                        spacing: 10
                        visible: page.view !== null && page.view.state === "error"

                        Rectangle {
                            Layout.alignment: Qt.AlignHCenter
                            width: 42
                            height: 42
                            radius: 21
                            color: "#FDECF1"

                            Text {
                                anchors.centerIn: parent
                                text: "!"
                                color: "#D05A7A"
                                font.pixelSize: 20
                                font.bold: true
                            }
                        }

                        Text {
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignHCenter
                            text: qsTr("无法打开这个数据库")
                            color: "#5A4A66"
                            font.pixelSize: 13
                            font.bold: true
                        }

                        Text {
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignHCenter
                            text: page.view !== null ? page.view.errorText : ""
                            color: "#A593AE"
                            font.pixelSize: 11
                            wrapMode: Text.Wrap
                        }

                        PillButton {
                            Layout.alignment: Qt.AlignHCenter
                            implicitWidth: 126
                            implicitHeight: 34
                            fontSize: 12
                            label: qsTr("返回解密页")
                            onClicked: page.back()
                        }
                    }

                    ColumnLayout {
                        anchors.centerIn: parent
                        spacing: 8
                        visible: page.view !== null && page.view.state !== "opening" && page.view.state !== "error"

                        Item {
                            Layout.alignment: Qt.AlignHCenter
                            width: 46
                            height: 40

                            Rectangle {
                                width: 46
                                height: 32
                                radius: 12
                                color: "#F3E4EE"
                            }

                            Rectangle {
                                x: 10
                                y: 28
                                width: 12
                                height: 12
                                rotation: 45
                                color: "#F3E4EE"
                            }
                        }

                        Text {
                            Layout.alignment: Qt.AlignHCenter
                            text: page.view !== null && page.view.conversations.length === 0 ? qsTr("这个数据库里没有可展示的会话") : qsTr("从左侧选择一个会话，即可查看聊天记录")
                            color: "#B0A0B9"
                            font.pixelSize: 12
                        }

                        Text {
                            Layout.alignment: Qt.AlignHCenter
                            text: qsTr("数据只在本机读取，程序不会修改数据库文件")
                            color: "#C8BBD0"
                            font.pixelSize: 10
                        }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 30
                    color: "#FDF8FB"

                    Text {
                        anchors.centerIn: parent
                        text: qsTr("只读查阅模式 · 内容不会离开本机")
                        color: "#C0B2C9"
                        font.pixelSize: 10
                    }
                }
            }
        }

        Rectangle {
            Layout.fillHeight: true
            Layout.preferredWidth: page.detailOpen ? 288 : 0
            visible: page.detailOpen
            color: "#FDFAFD"

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 12
                spacing: 10

                Text {
                    Layout.fillWidth: true
                    text: qsTr("会话信息")
                    color: "#4B3B57"
                    font.pixelSize: 14
                    font.bold: true
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10

                    Avatar {
                        diameter: 44
                        displayName: page.view.currentTitle
                        userName: page.view.currentTalker
                        view: page.view
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2

                        Text {
                            Layout.fillWidth: true
                            text: page.view.currentTitle
                            color: "#4B3B57"
                            font.pixelSize: 13
                            font.bold: true
                            elide: Text.ElideRight
                        }

                        Text {
                            Layout.fillWidth: true
                            text: page.kindLabel(page.view.currentKind)
                            color: "#A593AE"
                            font.pixelSize: 11
                        }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: talkerColumn.implicitHeight + 16
                    radius: 10
                    color: "#FFFFFF"
                    border.color: "#F0E2EA"

                    ColumnLayout {
                        id: talkerColumn
                        anchors.fill: parent
                        anchors.margins: 8
                        spacing: 4

                        Text {
                            text: qsTr("会话标识")
                            color: "#B0A0B9"
                            font.pixelSize: 10
                        }

                        Text {
                            Layout.fillWidth: true
                            text: page.view.currentTalker
                            color: "#6B5A78"
                            font.pixelSize: 11
                            wrapMode: Text.WrapAnywhere
                        }

                        Text {
                            text: qsTr("点击复制")
                            color: "#C9A9D8"
                            font.pixelSize: 10
                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: page.copyText(page.view.currentTalker)
                            }
                        }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: infoColumn.implicitHeight + 16
                    radius: 10
                    color: "#FFFFFF"
                    border.color: "#F0E2EA"

                    ColumnLayout {
                        id: infoColumn
                        anchors.fill: parent
                        anchors.margins: 8
                        spacing: 4

                        Text {
                            text: qsTr("数据库")
                            color: "#B0A0B9"
                            font.pixelSize: 10
                        }

                        Text {
                            Layout.fillWidth: true
                            text: page.view.versionLabel
                            color: "#6B5A78"
                            font.pixelSize: 11
                        }

                        Text {
                            Layout.fillWidth: true
                            text: page.view.databasePath
                            color: "#A593AE"
                            font.pixelSize: 10
                            wrapMode: Text.WrapAnywhere
                        }

                        Text {
                            Layout.fillWidth: true
                            text: page.view.selfName.length > 0 ? qsTr("本人：%1").arg(page.view.selfName) : ""
                            color: "#A593AE"
                            font.pixelSize: 10
                        }
                    }
                }

                Text {
                    visible: page.view.currentKind === 2
                    Layout.fillWidth: true
                    text: qsTr("群成员（%1）").arg(page.view.members.length)
                    color: "#4B3B57"
                    font.pixelSize: 12
                    font.bold: true
                }

                ListView {
                    visible: page.view.currentKind === 2
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    model: page.view.members
                    spacing: 2
                    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                    delegate: RowLayout {
                        required property var modelData
                        width: ListView.view.width
                        height: 34
                        spacing: 8

                        Avatar {
                            diameter: 24
                            displayName: modelData.name
                            userName: modelData.userName
                            view: page.view
                        }

                        Text {
                            Layout.fillWidth: true
                            text: modelData.name
                            color: "#6B5A78"
                            font.pixelSize: 11
                            elide: Text.ElideRight
                        }
                    }
                }

                Item { Layout.fillHeight: true }
            }
        }
    }
}
