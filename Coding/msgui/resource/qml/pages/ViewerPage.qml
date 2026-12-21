import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import WeChatMsgDump 1.0
import "../components"
import "../theme"

// WeChat-style three-pane viewer: rail | conversation/contact list | chat.
// All view-model logic (filtering, sorting, search orchestration, focus
// highlighting) lives here; presentation is delegated to components.
Item {
    id: page
    property var view
    property var imageExporter: null
    property real windowMargin: 0
    // Outer window corner radius; 0 while maximized. Rectangle clip is square,
    // so each surface that paints a window corner rounds that corner itself;
    // same-colour edge strips keep the interior seams square.
    property real shellRadius: 0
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
    property int contactFilter: -1
    signal back()

    readonly property bool hasSelection: view !== null && view.currentTalker.length > 0
    readonly property var shownConversations: sortedConversations(view !== null ? view.conversations : [], filter, query, sortField, sortAscending)
    readonly property var contactRows: refreshContactRows()
    // Contacts tab preview: clicking a contact fills this pane instead of
    // jumping into the chat; opening the conversation stays an explicit action.
    property string contactTalker: ""
    property var contactProfile: null
    readonly property bool contactPaneOpen: page.mode === "contacts" && page.contactTalker.length > 0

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

    function refreshContactRows() {
        if (page.view === null)
            return []
        page.view.contactRevision
        return page.view.contactRows(page.query, page.contactFilter)
    }

    function contactCategoryLabel(category) {
        if (category === 1)
            return qsTr("Friends")
        if (category === 2)
            return qsTr("Group Chats")
        if (category === 3)
            return qsTr("Official Accounts")
        if (category === 4)
            return qsTr("Enterprise")
        if (category === 5)
            return qsTr("System")
        if (category === 6)
            return qsTr("Strangers")
        return qsTr("Uncategorized")
    }

    function contactGroupTitle(category, hasHistory) {
        return page.contactCategoryLabel(category) + " · "
                + (hasHistory ? qsTr("With chat history") : qsTr("No chat history"))
    }

    function contactCategoryCount(category) {
        if (page.view === null)
            return 0
        var stats = page.view.contactSummary
        var total = 0
        for (var index = 0; index < stats.length; ++index) {
            if (category < 0 || stats[index].category === category)
                total += stats[index].total
        }
        return total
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

    function selectContact(userName) {
        if (userName === undefined || userName === null || userName.length === 0)
            return
        page.contactTalker = userName
        page.detailOpen = false
        page.searchOpen = false
        page.searchResultsOpen = false
        page.refreshContactProfile()
    }

    function clearContactSelection() {
        page.contactTalker = ""
        page.contactProfile = null
    }

    function refreshContactProfile() {
        if (page.view === null || page.contactTalker.length === 0) {
            page.contactProfile = null
            return
        }
        page.contactProfile = page.view.personInfo(page.contactTalker, "")
    }

    //! Resolves \a userName and shows the shared person card next to \a anchorItem.
    function showPersonCard(userName, fallbackName, anchorItem) {
        if (page.view === null || userName === undefined || userName === null || userName.length === 0)
            return
        var name = fallbackName === undefined || fallbackName === null ? "" : fallbackName
        personCard.openFor(page.view.personInfo(userName, name), anchorItem)
    }

    function searchFromOutside(keyword, currentChat) {
        if (currentChat === true) {
            page.searchScopeAll = false
            page.searchKeyword = keyword
            page.searchOpen = true
            searchComposer.setKeyword(keyword)
            page.runSearch()
            return
        }
        page.globalSearch(keyword)
    }

    function openDetailsFromOutside() {
        if (!page.hasSelection)
            return
        page.detailOpen = true
        if (page.view.currentKind === 2)
            page.view.loadMembers(page.view.currentTalker)
    }

    // Harness entry points (used by msgui_smoke --contacts/--contact-index/
    // --person): they exercise the same handlers a user click runs.
    function showContactsFromOutside() {
        page.mode = "contacts"
        page.detailOpen = false
    }

    function openContactAtFromOutside(index) {
        page.mode = "contacts"
        if (index < 0 || index >= page.contactRows.length)
            return
        var row = page.contactRows[index]
        if (row.header === true || row.contact === undefined)
            return
        page.selectContact(row.contact.userName)
    }

    function openPersonCardFromOutside(userName, fallbackName) {
        page.showPersonCard(userName, fallbackName === undefined ? "" : fallbackName, null)
    }

    function showAnalyticsFromOutside(scope, rangeDays, talkers) {
        page.detailOpen = false
        analyticsPage.scope = Number(scope) === 1 ? 1 : 2
        analyticsPage.rangeDays = rangeDays === undefined || rangeDays === null ? 0 : Number(rangeDays)
        if (talkers !== undefined && talkers !== null)
            analyticsPage.selection = Array.prototype.slice.call(talkers)
        page.mode = "analytics"
        analyticsPage.startAnalysis()
    }



    function globalSearch(keyword) {
        page.searchScopeAll = true
        page.searchKeyword = keyword
        page.searchOpen = true
        page.searchResultsOpen = true
        page.runSearch()
    }

    function toggleSearch() {
        if (page.searchOpen || page.searchResultsOpen) {
            page.closeSearch()
            return
        }
        page.searchScopeAll = false
        page.searchKeyword = ""
        page.searchOpen = true
        searchComposer.setKeyword("")
        Qt.callLater(function() { searchComposer.focusInput() })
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
                page.view.consumeFocus()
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

        function onConversationsChanged() {
            page.refreshContactProfile()
        }

        function onDatabaseChanged() {
            page.clearContactSelection()
        }
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        RailBar {
            Layout.fillHeight: true
            Layout.preferredWidth: Theme.railWidth
            view: page.view
            mode: page.mode
            cornerRadius: page.shellRadius
            onConversationsRequested: page.mode = "conversations"
            onContactsRequested: page.mode = "contacts"
            onAnalyticsRequested: page.mode = "analytics"
            onBackRequested: page.back()
            onSelfInfoRequested: function(anchor) {
                page.showPersonCard(page.view !== null ? page.view.selfTalker : "", page.view !== null ? page.view.selfName : "", anchor)
            }
        }

        Rectangle {
                Layout.fillHeight: true
                Layout.preferredWidth: Theme.listWidth
                color: Theme.listBackground
                objectName: "conversationListColumn"
                visible: page.mode !== "analytics"

            ColumnLayout {
                anchors.fill: parent
                anchors.topMargin: Theme.titleBarHeight
                spacing: 0

                Item {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 50

                    Rectangle {
                        anchors.fill: parent
                        anchors.leftMargin: 10
                        anchors.rightMargin: 10
                        anchors.topMargin: 9
                        anchors.bottomMargin: 9
                        radius: Theme.radiusMedium
                        color: Theme.searchFieldBackground

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 8
                            anchors.rightMargin: 8
                            spacing: 6

                            Image {
                                Layout.preferredWidth: 16
                                Layout.preferredHeight: 16
                                source: "qrc:/icons/ic_search_muted.svg"
                                fillMode: Image.PreserveAspectFit
                                sourceSize.width: 32
                                sourceSize.height: 32
                            }

                            TextField {
                                id: listFilter
                                Layout.fillWidth: true
                                placeholderText: qsTr("Search")
                                color: Theme.textPrimary
                                font.pixelSize: 12
                                selectByMouse: true
                                leftPadding: 0
                                rightPadding: 0
                                topPadding: 0
                                bottomPadding: 0
                                background: Item {}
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
                        }
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    Layout.leftMargin: 10
                    Layout.rightMargin: 10
                    Layout.bottomMargin: 6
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
                            implicitWidth: chipLabel.implicitWidth + 14
                            implicitHeight: 22
                            radius: Theme.radiusSmall
                            color: page.filter === modelData.key ? Theme.hoverOverlay : "transparent"

                            Text {
                                id: chipLabel
                                anchors.centerIn: parent
                                text: modelData.label
                                color: page.filter === modelData.key ? Theme.textPrimary : Theme.textSecondary
                                font.pixelSize: 11
                            }

                            ClickArea {
                                accessibleName: qsTr("%1 conversations").arg(modelData.label)
                                accessibleRole: Accessible.RadioButton
                                accessibleCheckable: true
                                accessibleChecked: page.filter === modelData.key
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
                    Layout.leftMargin: 10
                    Layout.rightMargin: 10
                    Layout.bottomMargin: 6
                    visible: page.mode === "conversations"
                    spacing: 6

                    Text {
                        text: qsTr("Sort")
                        color: Theme.textSecondary
                        font.pixelSize: 10
                    }

                    Repeater {
                        model: [
                            { key: "time", label: qsTr("Time") },
                            { key: "count", label: qsTr("Count") }
                        ]

                        delegate: Rectangle {
                            required property var modelData
                            implicitWidth: sortLabel.implicitWidth + 14
                            implicitHeight: 20
                            radius: Theme.radiusSmall
                            color: page.sortField === modelData.key ? Theme.hoverOverlay : "transparent"

                            Text {
                                id: sortLabel
                                anchors.centerIn: parent
                                text: modelData.label
                                color: page.sortField === modelData.key ? Theme.textPrimary : Theme.textSecondary
                                font.pixelSize: 10
                            }

                            ClickArea {
                                accessibleName: qsTr("Sort by %1").arg(modelData.label)
                                accessibleRole: Accessible.RadioButton
                                accessibleCheckable: true
                                accessibleChecked: page.sortField === modelData.key
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: page.sortField = modelData.key
                            }
                        }
                    }

                    Rectangle {
                        implicitWidth: 20
                        implicitHeight: 20
                        radius: Theme.radiusSmall
                        color: directionArea.containsMouse ? Theme.hoverOverlay : "transparent"

                        Text {
                            anchors.centerIn: parent
                            text: page.sortAscending ? "↑" : "↓"
                            color: Theme.textSecondary
                            font.pixelSize: 11
                        }

                        ClickArea {
                            id: directionArea
                            accessibleName: qsTr("Reverse sort direction")
                            accessibleDescription: page.sortAscending ? qsTr("Currently ascending") : qsTr("Currently descending")
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: page.sortAscending = !page.sortAscending
                        }
                    }

                    Item { Layout.fillWidth: true }
                }

                Flow {
                    Layout.fillWidth: true
                    Layout.leftMargin: 10
                    Layout.rightMargin: 10
                    Layout.bottomMargin: 6
                    spacing: 6
                    visible: page.mode === "contacts"

                    Repeater {
                        model: [
                            { key: -1, label: qsTr("All") },
                            { key: 1, label: qsTr("Friends") },
                            { key: 2, label: qsTr("Group Chats") },
                            { key: 3, label: qsTr("Official Accounts") },
                            { key: 4, label: qsTr("Enterprise") },
                            { key: 6, label: qsTr("Strangers") },
                            { key: 5, label: qsTr("System") }
                        ]

                        delegate: Rectangle {
                            required property var modelData
                            implicitWidth: contactChipText.implicitWidth + 14
                            implicitHeight: 22
                            radius: Theme.radiusSmall
                            color: page.contactFilter === modelData.key ? Theme.hoverOverlay : "transparent"

                            Text {
                                id: contactChipText
                                anchors.centerIn: parent
                                text: modelData.label + " " + page.contactCategoryCount(modelData.key)
                                color: page.contactFilter === modelData.key ? Theme.textPrimary : Theme.textSecondary
                                font.pixelSize: 10
                            }

                            ClickArea {
                                accessibleName: contactChipText.text
                                accessibleRole: Accessible.RadioButton
                                accessibleCheckable: true
                                accessibleChecked: page.contactFilter === modelData.key
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: page.contactFilter = modelData.key
                            }
                        }
                    }
                }

                ListView {
                    id: sidebarList
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: 0
                    visible: page.mode === "conversations"
                    model: page.shownConversations
                    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                    delegate: Rectangle {
                        required property var modelData
                        width: sidebarList.width
                        height: 64
                        color: {
                            if (page.view !== null && page.view.currentTalker === modelData.talker)
                                return Theme.rowSelected
                            return conversationArea.containsMouse ? Theme.hoverOverlay : "transparent"
                        }
                        readonly property bool selected: page.view !== null && page.view.currentTalker === modelData.talker
                        readonly property color secondaryText: selected ? "#D8F3E3" : Theme.textSecondary

                        Avatar {
                            id: rowAvatar
                            anchors.left: parent.left
                            anchors.leftMargin: 12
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
                            anchors.topMargin: 12
                            anchors.right: rowTime.left
                            anchors.rightMargin: 8
                            text: modelData.name
                            color: parent.selected ? Theme.textOnSelected : Theme.textPrimary
                            font.pixelSize: 13
                            elide: Text.ElideRight
                            maximumLineCount: 1
                        }

                        Text {
                            id: rowTime
                            anchors.right: parent.right
                            anchors.rightMargin: 12
                            anchors.top: parent.top
                            anchors.topMargin: 14
                            text: modelData.timeText
                            color: parent.secondaryText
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
                            textFormat: Text.PlainText
                            color: parent.secondaryText
                            font.pixelSize: 11
                            elide: Text.ElideRight
                            maximumLineCount: 1
                        }

                        Text {
                            anchors.right: parent.right
                            anchors.rightMargin: 12
                            anchors.bottom: parent.bottom
                            anchors.bottomMargin: 10
                            text: modelData.messageCount > 0 ? qsTr("%1 messages").arg(modelData.messageCount) : ""
                            color: parent.secondaryText
                            font.pixelSize: 10
                        }

                        ClickArea {
                            id: conversationArea
                            accessibleName: modelData.name
                            accessibleDescription: modelData.preview
                            accessibleRole: Accessible.ListItem
                            accessibleSelectable: true
                            accessibleSelected: parent.selected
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
                    spacing: 0
                    visible: page.mode === "contacts"
                    model: page.contactRows
                    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                    delegate: Item {
                        required property var modelData
                        width: sidebarList.width
                        height: modelData.header ? 30 : 54

                        Rectangle {
                            anchors.fill: parent
                            visible: !modelData.header
                            color: page.contactTalker === modelData.contact.userName || contactArea.containsMouse ? Theme.hoverOverlay : "transparent"
                        }

                        Rectangle {
                            anchors.fill: parent
                            visible: modelData.header
                            color: contactHeaderArea.containsMouse ? Theme.hoverOverlay : "transparent"

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 12
                                anchors.rightMargin: 12
                                spacing: 6

                                Text {
                                    text: modelData.collapsed ? "▸" : "▾"
                                    color: Theme.textSecondary
                                    font.pixelSize: 10
                                }

                                Text {
                                    Layout.fillWidth: true
                                    text: page.contactGroupTitle(modelData.category, modelData.hasChatHistory)
                                    color: Theme.textSecondary
                                    font.pixelSize: 11
                                    elide: Text.ElideRight
                                }

                                Text {
                                    text: modelData.count
                                    color: Theme.textSecondary
                                    font.pixelSize: 10
                                }
                            }

                            ClickArea {
                                id: contactHeaderArea
                                accessibleName: page.contactGroupTitle(modelData.category, modelData.hasChatHistory)
                                accessibleDescription: modelData.collapsed ? qsTr("Collapsed") : qsTr("Expanded")
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: page.view.toggleContactGroup(modelData.groupKey)
                            }
                        }

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 12
                            anchors.rightMargin: 12
                            spacing: 10
                            visible: !modelData.header

                            Avatar {
                                diameter: 34
                                displayName: modelData.contact.name
                                userName: modelData.contact.userName
                                view: page.view
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2

                                Text {
                                    Layout.fillWidth: true
                                    text: modelData.contact.name
                                    color: Theme.textPrimary
                                    font.pixelSize: 13
                                    elide: Text.ElideRight
                                }

                                Text {
                                    Layout.fillWidth: true
                                    text: {
                                        var contact = modelData.contact
                                        if (contact.remark.length > 0)
                                            return qsTr("Remark: %1").arg(contact.remark)
                                        if (contact.alias.length > 0)
                                            return contact.alias
                                        return contact.userName
                                    }
                                    color: Theme.textSecondary
                                    font.pixelSize: 10
                                    elide: Text.ElideRight
                                }
                            }
                        }

                        ClickArea {
                            id: contactArea
                            accessibleName: modelData.contact.name
                            accessibleRole: Accessible.ListItem
                            accessibleSelectable: true
                            accessibleSelected: page.contactTalker === modelData.contact.userName
                            anchors.fill: parent
                            enabled: !modelData.header
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: page.selectContact(modelData.contact.userName)
                        }
                    }
                }
            }
        }

        // Chat statistics replace both the conversation list and the chat pane so
        // the charts get the full width; conversations are picked inside the page.
        AnalyticsPage {
            id: analyticsPage
            objectName: "analyticsPage"
            Layout.fillHeight: true
            Layout.fillWidth: true
            visible: page.mode === "analytics"
            view: page.view
            imageExporter: page.imageExporter
            shellRadius: page.shellRadius
            windowMargin: page.windowMargin
            onConversationRequested: function(talker) {
                if (page.view === null)
                    return
                page.view.selectConversation(talker)
                page.mode = "conversations"
            }
        }

        Rectangle {
            Layout.fillHeight: true
            Layout.fillWidth: true
            color: Theme.chatBackground
            radius: page.detailOpen ? 0 : page.shellRadius
            visible: page.mode !== "analytics"

            Rectangle {
                anchors.left: parent.left
                width: page.shellRadius
                height: parent.height
                color: Theme.chatBackground
                visible: page.shellRadius > 0
            }

            ColumnLayout {
                anchors.fill: parent
                anchors.topMargin: Theme.titleBarHeight
                spacing: 0
                visible: page.mode !== "contacts" && page.mode !== "analytics"

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: Theme.headerHeight
                    color: Theme.chatBackground
                    radius: page.detailOpen ? 0 : page.shellRadius

                    Rectangle {
                        anchors.bottom: parent.bottom
                        width: parent.width
                        height: page.shellRadius
                        color: Theme.chatBackground
                        visible: page.shellRadius > 0
                    }

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 20
                        anchors.rightMargin: 12
                        spacing: 6

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 2

                            Text {
                                Layout.fillWidth: true
                                text: page.hasSelection ? page.view.currentTitle : (page.view !== null && page.view.state === "opening" ? qsTr("Opening database…") : (page.view !== null && page.view.state === "error" ? qsTr("Unable to open database") : ""))
                                color: Theme.textPrimary
                                font.pixelSize: 16
                                elide: Text.ElideRight
                            }

                            Text {
                                Layout.fillWidth: true
                                text: page.hasSelection ? qsTr("%1 · %2 messages").arg(page.kindLabel(page.view.currentKind)).arg(page.view.messageCount) : ""
                                color: Theme.textSecondary
                                font.pixelSize: 10
                            }
                        }

                        IconButton {
                            objectName: "viewerSearchButton"
                            accessibleName: qsTr("Search messages")
                            visible: page.hasSelection
                            source: "qrc:/icons/ic_search_regular.svg"
                            onClicked: page.toggleSearch()
                        }

                        IconButton {
                            objectName: "viewerDetailsButton"
                            accessibleName: qsTr("Conversation details")
                            visible: page.hasSelection
                            source: "qrc:/icons/ic_more.svg"
                            onClicked: {
                                page.detailOpen = !page.detailOpen
                                if (page.detailOpen && page.view.currentKind === 2)
                                    page.view.loadMembers(page.view.currentTalker)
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

                            ActionButton {
                                anchors.centerIn: parent
                                implicitWidth: 150
                                implicitHeight: 28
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
                                onPersonRequested: function(userName, fallbackName, anchor) {
                                    page.showPersonCard(userName, fallbackName, anchor)
                                }
                            }
                        }
                    }

                    Text {
                        anchors.centerIn: parent
                        z: 1
                        visible: page.view !== null && !page.view.loading && page.view.messageCount === 0
                        text: qsTr("No messages to show in this conversation")
                        color: Theme.textSecondary
                        font.pixelSize: 12
                    }

                    Loader {
                        anchors.fill: parent
                        active: page.searchResultsOpen && page.view !== null
                        visible: active
                        z: 3

                        sourceComponent: SearchResultsPanel {
                            view: page.view
                            scopeAll: page.searchScopeAll
                            cornerRadius: page.detailOpen ? 0 : page.shellRadius
                            onCloseRequested: page.closeSearch()
                            onResultActivated: function(talker, createTime, localId) {
                                page.view.selectConversation(talker)
                                page.view.loadAround(createTime, localId)
                                page.closeSearch()
                            }
                        }
                    }
                }

                SearchComposer {
                    id: searchComposer
                    Layout.fillWidth: true
                    Layout.leftMargin: 10
                    Layout.rightMargin: 10
                    Layout.bottomMargin: 10
                    Layout.preferredHeight: visible ? 96 : 0
                    visible: page.searchOpen && !page.searchScopeAll
                    searching: page.view !== null && page.view.searching
                    onSubmitted: function(keyword) {
                        page.searchKeyword = keyword
                        page.runSearch()
                    }
                    onDismissed: page.closeSearch()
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
                            color: Theme.textSecondary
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
                            color: "#FDECEC"

                            Text {
                                anchors.centerIn: parent
                                text: "!"
                                color: Theme.danger
                                font.pixelSize: 20
                                font.bold: true
                            }
                        }

                        Text {
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignHCenter
                            text: qsTr("Unable to open this database")
                            color: Theme.textPrimary
                            font.pixelSize: 13
                            font.bold: true
                        }

                        Text {
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignHCenter
                            text: page.view !== null ? page.view.errorText : ""
                            color: Theme.textSecondary
                            font.pixelSize: 11
                            wrapMode: Text.Wrap
                        }

                        ActionButton {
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

                        Image {
                            Layout.alignment: Qt.AlignHCenter
                            Layout.preferredWidth: 46
                            Layout.preferredHeight: 40
                            source: "qrc:/icons/ic_chat_gray.svg"
                            fillMode: Image.PreserveAspectFit
                            sourceSize.width: 92
                            sourceSize.height: 80
                        }

                        Text {
                            Layout.alignment: Qt.AlignHCenter
                            text: page.view !== null && page.view.conversations.length === 0 ? qsTr("No conversations to display in this database") : qsTr("Select a conversation on the left to view its messages")
                            color: Theme.textSecondary
                            font.pixelSize: 12
                        }
                    }
                }
            }

            // Contacts tab without a selection: guidance instead of the chat.
            Item {
                anchors.fill: parent
                anchors.topMargin: Theme.titleBarHeight
                visible: page.mode === "contacts" && !page.contactPaneOpen

                ColumnLayout {
                    anchors.centerIn: parent
                    spacing: 8

                    Image {
                        Layout.alignment: Qt.AlignHCenter
                        Layout.preferredWidth: 46
                        Layout.preferredHeight: 40
                        source: "qrc:/icons/ic_contacts_gray.svg"
                        fillMode: Image.PreserveAspectFit
                        sourceSize.width: 92
                        sourceSize.height: 80
                    }

                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: qsTr("Select a contact on the left to view details")
                        color: Theme.textSecondary
                        font.pixelSize: 12
                    }
                }
            }

            ContactProfile {
                id: contactProfilePane
                anchors.fill: parent
                visible: page.contactPaneOpen
                view: page.view
                info: page.contactProfile
                categoryText: page.contactProfile !== null ? page.contactCategoryLabel(page.contactProfile.category) : ""
                cornerRadius: page.shellRadius
                onOpenConversationRequested: function(talker) {
                    page.openConversation(talker)
                    page.mode = "conversations"
                }
                onCopyAccountRequested: function(account) {
                    page.copyText(account)
                }
                onCloseRequested: page.clearContactSelection()
            }
        }

        DetailsPanel {
            Layout.fillHeight: true
            Layout.preferredWidth: page.detailOpen ? Theme.detailsWidth : 0
            visible: page.detailOpen
            view: page.view
            cornerRadius: page.shellRadius
            kindText: page.view !== null ? page.kindLabel(page.view.currentKind) : ""
            onPersonRequested: function(userName, fallbackName, anchor) {
                page.showPersonCard(userName, fallbackName, anchor)
            }
        }
    }

    // Single shared instance of the generic person card; every avatar click
    // funnels through page.showPersonCard().
    PersonCard {
        id: personCard
        view: page.view
        categoryText: personCard.info !== null ? page.contactCategoryLabel(personCard.info.category) : ""
        onOpenConversationRequested: function(talker) {
            page.openConversation(talker)
            page.mode = "conversations"
        }
        onCopyAccountRequested: function(account) {
            page.copyText(account)
        }
    }
}
