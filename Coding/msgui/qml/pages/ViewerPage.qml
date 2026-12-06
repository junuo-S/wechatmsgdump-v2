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
    property bool searchResultsOpen: false
    property string filter: "all"
    property string query: ""
    property string searchKeyword: ""
    property bool searchScopeAll: false
    property string sortField: "time"
    property bool sortAscending: false
    signal back()

    readonly property bool hasSelection: view !== null && view.currentTalker.length > 0
    readonly property var shownConversations: sortedConversations(view !== null ? view.conversations : [], filter, query, sortField, sortAscending)
    readonly property var shownContacts: buildContacts(view !== null ? view.contacts : [], query)

    function kindLabel(kind) {
        if (kind === 2)
            return qsTr("Group Chats")
        if (kind === 3)
            return qsTr("Official Accounts")
        if (kind === 4)
            return qsTr("Enterprise")
        if (kind === 5)
            return qsTr("System")
        if (kind === 1)
            return qsTr("Friends")
        return qsTr("Conversations")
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

    function sortedConversations(source, currentFilter, needle, field, ascending) {
        var result = buildConversations(source, currentFilter, needle)
        var direction = ascending ? 1 : -1
        result.sort(function(left, right) {
            var leftValue = field === "count" ? (left.messageCount || 0) : (left.lastTime || 0)
            var rightValue = field === "count" ? (right.messageCount || 0) : (right.lastTime || 0)
            if (leftValue !== rightValue)
                return leftValue < rightValue ? -direction : direction
            var leftTime = left.lastTime || 0
            var rightTime = right.lastTime || 0
            if (leftTime !== rightTime)
                return leftTime < rightTime ? 1 : -1
            return (left.name || "").localeCompare(right.name || "")
        })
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
        page.searchResultsOpen = false
        page.detailOpen = false
        if (page.view !== null)
            page.view.clearSearch()
        page.view.selectConversation(talker)
    }

    function searchFromOutside(keyword) {
        page.globalSearch(keyword)
    }

    function globalSearch(keyword) {
        page.searchScopeAll = true
        page.searchKeyword = keyword
        page.searchOpen = true
        page.searchResultsOpen = true
        page.runSearch()
    }

    function runSearch() {
        if (page.searchKeyword.length === 0) {
            page.searchResultsOpen = false
            return
        }
        var scope = page.searchScopeAll ? "" : page.view.currentTalker
        if (scope.length === 0 && !page.searchScopeAll)
            return
        page.searchResultsOpen = true
        page.view.search(page.searchKeyword, scope)
    }

    function closeSearch() {
        page.searchOpen = false
        page.searchResultsOpen = false
        if (page.view !== null)
            page.view.clearSearch()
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
            page.searchOpen = false
            page.searchResultsOpen = false
            if (page.view !== null)
                page.view.clearSearch()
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
                        text: page.mode === "conversations" ? qsTr("Conversations") : qsTr("Contacts")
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
                    placeholderText: page.mode === "conversations" ? qsTr("Filter conversations, press Enter to search all chats") : qsTr("Filter contacts")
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
                    onTextChanged: {
                        if (text.length === 0) {
                            filterDebounce.stop()
                            page.query = ""
                        } else {
                            filterDebounce.restart()
                        }
                    }
                    onAccepted: page.globalSearch(text)

                    Timer {
                        id: filterDebounce
                        interval: 120
                        repeat: false
                        onTriggered: page.query = listFilter.text
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    visible: page.mode === "conversations"
                    spacing: 6

                    Repeater {
                        model: [
                            { key: "all", label: qsTr("All") },
                            { key: "group", label: qsTr("Group Chats") },
                            { key: "official", label: qsTr("Official Accounts") }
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

                RowLayout {
                    Layout.fillWidth: true
                    visible: page.mode === "conversations"
                    spacing: 6

                    Text {
                        text: qsTr("Sort")
                        color: "#C0B2C9"
                        font.pixelSize: 10
                    }

                    Repeater {
                        model: [
                            { key: "time", label: qsTr("Time") },
                            { key: "count", label: qsTr("Count") }
                        ]

                        delegate: Rectangle {
                            required property var modelData
                            implicitWidth: sortLabel.implicitWidth + 18
                            implicitHeight: 22
                            radius: 11
                            color: page.sortField === modelData.key ? "#FFE4EF" : "transparent"
                            border.color: page.sortField === modelData.key ? "#F3BFD6" : "#EFE3ED"

                            Text {
                                id: sortLabel
                                anchors.centerIn: parent
                                text: modelData.label
                                color: page.sortField === modelData.key ? "#C2568A" : "#A593AE"
                                font.pixelSize: 10
                            }

                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: page.sortField = modelData.key
                            }
                        }
                    }

                    Rectangle {
                        implicitWidth: 22
                        implicitHeight: 22
                        radius: 11
                        color: directionArea.containsMouse ? "#F5EEF4" : "transparent"
                        border.color: "#EFE3ED"

                        Text {
                            anchors.centerIn: parent
                            text: page.sortAscending ? "↑" : "↓"
                            color: "#A593AE"
                            font.pixelSize: 11
                        }

                        MouseArea {
                            id: directionArea
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: page.sortAscending = !page.sortAscending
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

                        Rectangle {
                            anchors.left: parent.left
                            anchors.leftMargin: 1
                            anchors.verticalCenter: parent.verticalCenter
                            width: 3
                            height: 26
                            radius: 1.5
                            color: "#E58FB4"
                            visible: page.view.currentTalker === modelData.talker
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
                            text: modelData.messageCount > 0 ? qsTr("%1 messages").arg(modelData.messageCount) : ""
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
                                    text: modelData.remark.length > 0 ? qsTr("Remark: %1").arg(modelData.remark) : modelData.userName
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
                                text: page.hasSelection ? page.view.currentTitle : (page.view !== null && page.view.state === "opening" ? qsTr("Opening database…") : (page.view !== null && page.view.state === "error" ? qsTr("Unable to open database") : ""))
                                color: "#4B3B57"
                                font.pixelSize: 15
                                font.bold: true
                                elide: Text.ElideRight
                            }

                            Text {
                                Layout.fillWidth: true
                                text: page.hasSelection ? qsTr("%1 · %2 messages").arg(page.kindLabel(page.view.currentKind)).arg(page.view.messageCount) : ""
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
                            label: page.searchOpen || page.searchResultsOpen ? qsTr("Collapse") : qsTr("Search")
                            onClicked: {
                                if (page.searchOpen || page.searchResultsOpen) {
                                    page.closeSearch()
                                    return
                                }
                                page.searchScopeAll = false
                                page.searchKeyword = ""
                                page.searchOpen = true
                                Qt.callLater(function() { searchField.forceActiveFocus() })
                            }
                        }

                        PillButton {
                            visible: page.hasSelection
                            implicitWidth: 76
                            implicitHeight: 30
                            fontSize: 11
                            primary: false
                            label: page.detailOpen ? qsTr("Hide Details") : qsTr("Details")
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
                    Layout.preferredHeight: visible ? 56 : 0
                    visible: page.searchOpen && !page.searchScopeAll
                    color: "#FDF8FB"

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 12
                        anchors.rightMargin: 12
                        spacing: 8

                        TextField {
                            id: searchField
                            Layout.fillWidth: true
                            placeholderText: qsTr("Search chat history")
                            color: "#5A4A66"
                            font.pixelSize: 12
                            leftPadding: 10
                            topPadding: 6
                            bottomPadding: 6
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
                            Keys.onEscapePressed: page.closeSearch()
                        }

                        PillButton {
                            implicitWidth: 72
                            implicitHeight: 30
                            fontSize: 11
                            label: qsTr("Search")
                            enabled: searchField.text.length > 0
                            onClicked: {
                                page.searchKeyword = searchField.text
                                page.runSearch()
                            }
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
                            implicitHeight: page.view !== null && page.view.hasOlder ? 50 : 0
                            height: implicitHeight
                            visible: height > 0

                            PillButton {
                                anchors.centerIn: parent
                                implicitWidth: 110
                                implicitHeight: 26
                                fontSize: 11
                                primary: false
                                label: qsTr("Load earlier messages")
                                enabled: page.view !== null && !page.view.loading
                                onClicked: page.view.loadOlder()
                            }
                        }

                        delegate: Item {
                            id: messageRowItem
                            required property int index
                            required property var modelData
                            width: messageList.width
                            height: bubble.implicitHeight

                            MessageBubble {
                                id: bubble
                                x: 28
                                width: messageRowItem.width - 56
                                height: implicitHeight
                                view: page.view
                                message: messageRowItem.modelData
                                avatarRevision: page.view !== null ? page.view.avatarRevision : 0
                                maxBubbleWidth: Math.max(200, (messageRowItem.width - 56) * 0.62)
                                highlighted: page.highlightLocalId > 0 && messageRowItem.modelData.localId === page.highlightLocalId
                                showDay: messageRowItem.index === 0 || (messageList.model[messageRowItem.index - 1] !== undefined && messageList.model[messageRowItem.index - 1].dayText !== messageRowItem.modelData.dayText)
                            }
                        }
                    }

                    Text {
                        anchors.centerIn: parent
                        z: 1
                        visible: page.view !== null && !page.view.loading && page.view.messageCount === 0
                        text: qsTr("No messages to show in this conversation")
                        color: "#B9A9C2"
                        font.pixelSize: 12
                    }
                Loader {
                    anchors.fill: parent
                    active: page.searchResultsOpen && page.view !== null
                    visible: active
                    z: 3

                    sourceComponent: Rectangle {
                        color: "#FFFCFD"
                        radius: 12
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
                                    text: page.view.searching ? qsTr("Searching…") : qsTr("Results · %1 · %2").arg(page.view.searchResults.length).arg(page.searchScopeAll ? qsTr("All chats") : qsTr("Current chat"))
                                    color: "#4B3B57"
                                    font.pixelSize: 13
                                    font.bold: true
                                }

                                PillButton {
                                    implicitWidth: 78
                                    implicitHeight: 28
                                    fontSize: 11
                                    primary: false
                                    label: qsTr("Close")
                                    onClicked: page.closeSearch()
                                }
                            }

                            Item {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                visible: page.view.searching

                                BusyIndicator {
                                    anchors.centerIn: parent
                                    running: page.view.searching
                                    implicitWidth: 28
                                    implicitHeight: 28
                                }
                            }

                            Text {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                verticalAlignment: Text.AlignVCenter
                                visible: !page.view.searching && page.view.searchResults.length === 0
                                text: qsTr("No matching messages. Try another keyword.")
                                color: "#A593AE"
                                font.pixelSize: 12
                                horizontalAlignment: Text.AlignHCenter
                            }

                            ListView {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                visible: !page.view.searching && page.view.searchResults.length > 0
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
                                            page.closeSearch()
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
                            text: qsTr("Opening database…")
                            color: "#8B7A95"
                            font.pixelSize: 12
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
                            text: qsTr("Unable to open this database")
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
                            label: qsTr("Back to Decrypt")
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
                            text: page.view !== null && page.view.conversations.length === 0 ? qsTr("No conversations to display in this database") : qsTr("Select a conversation on the left to view its messages")
                            color: "#B0A0B9"
                            font.pixelSize: 12
                        }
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
                    text: qsTr("Conversation Info")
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
                            text: qsTr("Conversation ID")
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
                            text: qsTr("Click to copy")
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
                            text: qsTr("Database")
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
                            text: page.view.selfName.length > 0 ? qsTr("Me: %1").arg(page.view.selfName) : ""
                            color: "#A593AE"
                            font.pixelSize: 10
                        }
                    }
                }

                Text {
                    visible: page.view.currentKind === 2
                    Layout.fillWidth: true
                    text: qsTr("Members (%1)").arg(page.view.members.length)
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
