import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../components"
import "../theme"

Rectangle {
    id: page
    property var view: null
    property real shellRadius: 0
    property int scope: 2
    property int rangeDays: 0
    property bool includeKeywords: true
    property var selection: []
    property var draftSelection: []
    property string customFrom: ""
    property string customTo: ""
    property bool customOpen: false
    property bool pickerOpen: false
    property bool pickerDirty: false
    property bool scopeChangePending: false
    property bool analysisStarted: false
    property string pickerQuery: ""
    property real pickerScrollY: 0
    property string customError: ""
    property string draftFrom: ""
    property string draftTo: ""
    property string pickTarget: "from"
    property int pickYear: new Date().getFullYear()
    property int pickMonth: new Date().getMonth() + 1
    property int dailyHoverIndex: -1
    property int hourHoverIndex: -1

    readonly property var report: view !== null ? view.analyticsReport : ({})
    readonly property bool busy: view !== null && view.analyticsBusy
    readonly property string errorText: view !== null ? view.analyticsError : ""
    readonly property bool hasReport: report !== undefined && report !== null && typeof report === "object" && report.hasOwnProperty("total")
    readonly property bool reportHasData: page.hasReport && page.selectionReady && Number(page.report.total) > 0
    readonly property bool selectionReady: page.scope !== 1 || page.selection.length > 0
    readonly property bool emptyStateVisible: !page.busy && page.errorText.length === 0
        && (!page.selectionReady || !page.hasReport || !page.reportHasData)
    readonly property var keywordItems: page.hasReport && page.report.keywords !== undefined && page.report.keywords !== null ? page.report.keywords : []
    readonly property var dailySeries: page.hasReport && page.report.days !== undefined ? page.bucketDays(page.report.days, 160) : []
    readonly property var hourItems: page.hasReport && page.report.hours !== undefined && page.report.hours.length === 24 ? page.report.hours : []
    readonly property int pickerVisibleCount: page.pickerItems(page.pickerQuery).length
    readonly property bool pickerAllChecked: {
        var items = page.pickerItems(page.pickerQuery)
        if (items.length === 0)
            return false
        for (var i = 0; i < items.length; ++i) {
            if (page.draftSelection.indexOf(items[i].talker) < 0)
                return false
        }
        return true
    }

    signal conversationRequested(string talker)

    color: Theme.chatBackground
    radius: page.shellRadius

    function formatCount(value) {
        var text = String(Math.round(Number(value) || 0))
        var result = ""
        var digits = 0
        for (var i = text.length - 1; i >= 0; --i) {
            result = text.charAt(i) + result
            if (++digits % 3 === 0 && i > 0)
                result = "," + result
        }
        return result
    }

    function formatDay(value) {
        var text = value === undefined || value === null ? "" : String(value)
        if (text.length >= 10 && text.charAt(4) === "-")
            return text.substring(0, 10)
        var number = Math.round(Number(value) || 0)
        if (number < 10000101)
            return ""
        text = String(number)
        return text.substring(0, 4) + "-" + text.substring(4, 6) + "-" + text.substring(6, 8)
    }

    function axisDayLabel(value, longSpan) {
        var text = page.formatDay(value)
        if (text.length < 10)
            return text
        return longSpan === true ? text.substring(0, 7) : text.substring(5, 10)
    }

    function parseDay(text) {
        var match = /^(\d{4})[-/](\d{1,2})[-/](\d{1,2})$/.exec(String(text || "").trim())
        if (match === null)
            return -1
        var year = Number(match[1])
        var month = Number(match[2])
        var day = Number(match[3])
        if (month < 1 || month > 12 || day < 1 || day > 31)
            return -1
        var stamp = new Date(year, month - 1, day, 0, 0, 0).getTime()
        var check = new Date(stamp)
        if (check.getFullYear() !== year || check.getMonth() !== month - 1 || check.getDate() !== day)
            return -1
        return Math.floor(stamp / 1000)
    }

    function endOfDay(text) {
        var start = page.parseDay(text)
        return start < 0 ? -1 : start + 86399
    }

    function pad2(value) {
        var number = Number(value)
        return number < 10 ? "0" + number : String(number)
    }

    function dayString(year, month, day) {
        return String(year) + "-" + page.pad2(month) + "-" + page.pad2(day)
    }

    function todayString() {
        var now = new Date()
        return page.dayString(now.getFullYear(), now.getMonth() + 1, now.getDate())
    }

    function shiftDayString(text, offset) {
        var stamp = page.parseDay(text)
        if (stamp < 0)
            return ""
        var date = new Date(stamp * 1000)
        date.setDate(date.getDate() + Number(offset || 0))
        return page.dayString(date.getFullYear(), date.getMonth() + 1, date.getDate())
    }

    // Fixed six-week calendar grid used by the custom range picker. Empty
    // leading/trailing cells keep the layout stable across months.
    function monthCells(year, month) {
        var y = Number(year)
        var m = Number(month)
        var cells = []
        if (!isFinite(y) || !isFinite(m) || m < 1 || m > 12)
            return cells
        var firstWeekday = new Date(y, m - 1, 1).getDay()
        var dayCount = new Date(y, m, 0).getDate()
        for (var i = 0; i < firstWeekday; ++i)
            cells.push({ day: 0, date: "" })
        for (var day = 1; day <= dayCount; ++day)
            cells.push({ day: day, date: page.dayString(y, m, day) })
        while (cells.length < 42)
            cells.push({ day: 0, date: "" })
        return cells
    }

    function positionPopup(popup, anchor) {
        if (popup === null || popup === undefined)
            return
        var overlay = popup.parent
        if (anchor === null || anchor === undefined || anchor.mapToItem === undefined || overlay === null || overlay === undefined) {
            popup.x = Math.max(8, Math.round((page.width - popup.width) / 2))
            popup.y = Math.max(8, Math.min(120, page.height - popup.height - 8))
            return
        }
        var point = anchor.mapToItem(overlay, 0, anchor.height)
        var x = point.x
        var y = point.y + 6
        if (x + popup.width > overlay.width - 8)
            x = overlay.width - popup.width - 8
        if (x < 8)
            x = 8
        if (y + popup.height > overlay.height - 8)
            y = point.y - anchor.height - popup.height - 6
        if (y < 8)
            y = 8
        popup.x = x
        popup.y = y
    }

    function customRangeText() {
        if (page.customFrom.length === 0 || page.customTo.length === 0)
            return ""
        var from = page.formatDay(page.customFrom)
        var to = page.formatDay(page.customTo)
        if (from.length === 0 || to.length === 0)
            return ""
        return from + " — " + to
    }

    function rangeSummary() {
        if (page.rangeDays < 0) {
            var text = page.customRangeText()
            return text.length > 0 ? text : qsTr("Custom range")
        }
        return page.rangeName(page.rangeDays)
    }

    function rangeName(days) {
        switch (Number(days)) {
        case 30: return qsTr("Last 30 days")
        case 90: return qsTr("Last 90 days")
        case 365: return qsTr("Last year")
        default: return qsTr("All time")
        }
    }

    function typeName(type) {
        switch (Number(type)) {
        case 1: return qsTr("Text")
        case 2: return qsTr("Images")
        case 3: return qsTr("Voice")
        case 4: return qsTr("Video")
        case 5: return qsTr("Stickers")
        case 6: return qsTr("Files")
        case 7: return qsTr("Links")
        case 8: return qsTr("Mini Programs")
        case 9: return qsTr("Merged Forwards")
        case 10: return qsTr("Quotes")
        case 11: return qsTr("Transfers")
        case 12: return qsTr("Red Packets")
        case 13: return qsTr("Locations")
        case 14: return qsTr("Contact Cards")
        case 15: return qsTr("Group Notices")
        case 16: return qsTr("Channels")
        case 17: return qsTr("Calls")
        case 18: return qsTr("System Notices")
        case 19: return qsTr("Pats")
        default: return qsTr("Other")
        }
    }

    function scopeName(value) {
        return Number(value) === 1 ? qsTr("Selected conversations") : qsTr("All conversations")
    }

    function scopeLabel(value) {
        if (Number(value) === 1 && page.selection.length > 0)
            return qsTr("Selected (%1)").arg(page.selection.length)
        return page.scopeName(value)
    }

    function isSelected(talker) {
        return page.draftSelection.indexOf(talker) >= 0
    }

    function toggleSelection(talker) {
        if (page.pickerOpen) {
            var draft = page.draftSelection.slice()
            var draftIndex = draft.indexOf(talker)
            if (draftIndex >= 0)
                draft.splice(draftIndex, 1)
            else
                draft.push(talker)
            page.draftSelection = draft
            page.pickerDirty = true
            return
        }
        var next = page.selection.slice()
        var index = next.indexOf(talker)
        if (index >= 0)
            next.splice(index, 1)
        else
            next.push(talker)
        page.selection = next
        if (page.scope === 1 && page.selection.length > 0)
            page.refreshAfterOptionChange()
    }

    function openPicker(anchor, scopeChange) {
        page.draftSelection = page.selection.slice()
        page.pickerOpen = true
        page.pickerDirty = false
        page.scopeChangePending = scopeChange === true
        pickerFilter.text = page.pickerQuery
        pickerPopup.open()
        Qt.callLater(function() {
            page.positionPopup(pickerPopup, anchor)
            pickerList.contentY = page.pickerScrollY
        })
    }

    function commitPicker() {
        var dirty = page.pickerDirty
        var scopeChanged = page.scopeChangePending
        if (!dirty && !scopeChanged)
            return
        page.pickerDirty = false
        page.scopeChangePending = false
        page.selection = page.draftSelection.slice()
        if (scopeChanged)
            page.scope = 1
        if ((dirty || scopeChanged) && page.scope === 1 && page.selection.length > 0)
            page.refreshAfterOptionChange()
    }

    function closePicker(commit) {
        page.pickerOpen = false
        if (commit === false) {
            page.pickerDirty = false
            page.scopeChangePending = false
        }
        pickerPopup.close()
        if (commit !== false)
            page.commitPicker()
    }

    function pickerItems(query) {
        if (page.view === null)
            return []
        var source = page.view.conversations || []
        var needle = String(query || "").toLowerCase()
        var items = []
        for (var i = 0; i < source.length && items.length < 200; ++i) {
            var item = source[i]
            if (!item || item.hidden)
                continue
            var name = String(item.name || "")
            var talker = String(item.talker || "")
            if (needle.length > 0 && name.toLowerCase().indexOf(needle) < 0 && talker.toLowerCase().indexOf(needle) < 0)
                continue
            items.push(item)
        }
        return items
    }

    function togglePickerSelectAll() {
        var items = page.pickerItems(page.pickerQuery)
        if (items.length === 0)
            return
        var next = page.draftSelection.slice()
        var allSelected = true
        for (var i = 0; i < items.length; ++i) {
            if (next.indexOf(items[i].talker) < 0) {
                allSelected = false
                break
            }
        }
        if (allSelected) {
            for (var j = 0; j < items.length; ++j) {
                var index = next.indexOf(items[j].talker)
                if (index >= 0)
                    next.splice(index, 1)
            }
        } else {
            for (var k = 0; k < items.length; ++k) {
                if (next.indexOf(items[k].talker) < 0)
                    next.push(items[k].talker)
            }
        }
        page.draftSelection = next
        page.pickerDirty = true
    }

    function clearPickerSelection() {
        if (page.draftSelection.length === 0)
            return
        page.draftSelection = []
        page.pickerDirty = true
    }

    function invertPickerSelection() {
        var items = page.pickerItems(page.pickerQuery)
        if (items.length === 0)
            return
        var next = page.draftSelection.slice()
        for (var i = 0; i < items.length; ++i) {
            var index = next.indexOf(items[i].talker)
            if (index >= 0)
                next.splice(index, 1)
            else
                next.push(items[i].talker)
        }
        page.draftSelection = next
        page.pickerDirty = true
    }

    function maxValue(values) {
        var peak = 1
        if (!values)
            return peak
        for (var i = 0; i < values.length; ++i)
            peak = Math.max(peak, Number(values[i]) || 0)
        return peak
    }

    function bucketDays(days, budget) {
        var source = days || []
        var limit = Math.max(1, Math.round(Number(budget) || 1))
        var single = function(item) { return ({ day: item.day, endDay: item.day, count: item.count, days: 1 }) }
        if (source.length <= limit)
            return source.map(single)
        var size = Math.ceil(source.length / limit)
        var buckets = []
        for (var i = 0; i < source.length; i += size) {
            var end = Math.min(source.length, i + size)
            var total = 0
            for (var j = i; j < end; ++j)
                total += Number(source[j].count) || 0
            buckets.push({ day: source[i].day, endDay: source[end - 1].day, count: total, days: end - i })
        }
        return buckets
    }

    function seriesIndexAt(x, width, count) {
        var total = Math.max(1, Math.round(Number(count) || 1))
        var slot = width / total
        if (slot <= 0)
            return -1
        var index = Math.floor(x / slot)
        return Math.max(0, Math.min(total - 1, index))
    }

    function requestRefresh() {
        if (view === null)
            return
        var payload = { scope: page.scope, includeKeywords: page.includeKeywords, keywordLimit: 60, topLimit: 20 }
        if (page.rangeDays > 0) {
            payload.fromTime = Math.round(Date.now() / 1000) - page.rangeDays * 86400
        } else if (page.rangeDays < 0) {
            var from = page.parseDay(page.customFrom)
            var to = page.endOfDay(page.customTo)
            if (from >= 0)
                payload.fromTime = from
            if (to >= 0)
                payload.toTime = to
        }
        if (page.scope === 1) {
            if (page.selection.length === 0)
                return
            payload.talkers = page.selection.slice()
        }
        view.buildAnalytics(payload)
    }

    function startAnalysis() {
        if (view === null || (page.scope === 1 && page.selection.length === 0))
            return
        page.analysisStarted = true
        page.requestRefresh()
    }

    function refreshAfterOptionChange() {
        if (page.analysisStarted)
            page.requestRefresh()
    }

    function applyCustomRange(fromText, toText) {
        var from = page.parseDay(fromText)
        var to = page.parseDay(toText)
        if (from < 0 || to < 0) {
            page.customError = qsTr("Enter both dates as yyyy-MM-dd.")
            return false
        }
        if (from > to) {
            page.customError = qsTr("The start date must not be after the end date.")
            return false
        }
        page.customFrom = page.formatDay(fromText)
        page.customTo = page.formatDay(toText)
        page.closeCustomRange()
        page.rangeDays = -1
        page.refreshAfterOptionChange()
        return true
    }

    function initCustomPicker() {
        var from = page.formatDay(page.customFrom)
        var to = page.formatDay(page.customTo)
        var validFrom = page.parseDay(from) >= 0
        var validTo = page.parseDay(to) >= 0
        if (!validFrom && !validTo) {
            to = page.todayString()
            from = page.shiftDayString(to, -30)
        } else if (!validFrom) {
            from = to
        } else if (!validTo) {
            to = from
        }
        if (page.parseDay(from) > page.parseDay(to)) {
            var swap = from
            from = to
            to = swap
        }
        page.draftFrom = from
        page.draftTo = to
        var focusDate = page.pickTarget === "to" ? to : from
        var stamp = page.parseDay(focusDate)
        if (stamp >= 0) {
            var date = new Date(stamp * 1000)
            page.pickYear = date.getFullYear()
            page.pickMonth = date.getMonth() + 1
        }
    }

    function openCustomRange(target, anchor) {
        page.pickTarget = target === "to" ? "to" : "from"
        page.customError = ""
        page.initCustomPicker()
        page.customOpen = true
        customRangePopup.open()
        Qt.callLater(function() {
            page.positionPopup(customRangePopup, anchor)
        })
    }

    function closeCustomRange() {
        page.customOpen = false
        page.customError = ""
        customRangePopup.close()
    }

    function setPickerTarget(target) {
        page.pickTarget = target === "to" ? "to" : "from"
        var value = page.pickTarget === "from" ? page.draftFrom : page.draftTo
        var stamp = page.parseDay(value)
        if (stamp >= 0) {
            var date = new Date(stamp * 1000)
            page.pickYear = date.getFullYear()
            page.pickMonth = date.getMonth() + 1
        }
    }

    function pickCustomDate(dateText) {
        var value = page.formatDay(dateText)
        if (value.length === 0)
            return
        if (page.pickTarget === "from") {
            page.draftFrom = value
            if (page.parseDay(page.draftTo) >= 0 && page.parseDay(page.draftFrom) > page.parseDay(page.draftTo))
                page.draftTo = value
            page.pickTarget = "to"
        } else {
            page.draftTo = value
            if (page.parseDay(page.draftFrom) >= 0 && page.parseDay(page.draftTo) < page.parseDay(page.draftFrom))
                page.draftFrom = value
        }
    }

    function isDraftDay(dateText) {
        return dateText.length > 0 && (dateText === page.draftFrom || dateText === page.draftTo)
    }

    function isDraftInRange(dateText) {
        var stamp = page.parseDay(dateText)
        var from = page.parseDay(page.draftFrom)
        var to = page.parseDay(page.draftTo)
        return stamp > from && stamp < to
    }

    function shiftPickerMonth(delta) {
        var month = page.pickMonth + Number(delta || 0)
        var year = page.pickYear
        while (month < 1) {
            month += 12
            --year
        }
        while (month > 12) {
            month -= 12
            ++year
        }
        page.pickYear = year
        page.pickMonth = month
    }

    function shiftPickerYear(delta) {
        page.pickYear = page.pickYear + Number(delta || 0)
    }

    function selectPresetRange(days) {
        page.rangeDays = days
        page.closeCustomRange()
        page.refreshAfterOptionChange()
    }

    function selectScope(value, anchor) {
        var next = Number(value) === 1 ? 1 : 2
        var changed = page.scope !== next
        if (next === 1) {
            if (page.pickerOpen)
                page.closePicker(true)
            else {
                page.openPicker(anchor, changed)
                if (changed && page.selection.length > 0)
                    page.pickerDirty = true
            }
        } else {
            page.closePicker(false)
            if (changed) {
                page.scope = 2
                page.refreshAfterOptionChange()
            }
        }
    }

    onVisibleChanged: {
        if (!visible) {
            if (page.pickerOpen)
                page.closePicker(false)
            if (page.customOpen)
                page.closeCustomRange()
            return
        }
    }

    Item {
        id: headerArea
        anchors.top: parent.top
        anchors.topMargin: Theme.titleBarHeight
        anchors.left: parent.left
        anchors.right: parent.right
        height: Theme.headerHeight

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 20
            anchors.rightMargin: 16
            spacing: 8

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2

                Text {
                    text: qsTr("Chat Analytics")
                    color: Theme.textPrimary
                    font.pixelSize: Theme.fontTitle
                    font.bold: true
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }

                Text {
                    text: {
                        var parts = [page.scopeName(page.scope), page.rangeSummary()]
                        if (page.hasReport)
                            parts.push(qsTr("%1 messages").arg(page.formatCount(page.report.total)))
                        return parts.join(" · ")
                    }
                    color: Theme.textSecondary
                    font.pixelSize: Theme.fontSmall
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }
            }

        }
    }

    ColumnLayout {
        id: controls
        objectName: "analyticsControls"
        anchors.top: headerArea.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: 20
        anchors.rightMargin: 20
        spacing: 6

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Text {
                text: qsTr("Scope")
                color: Theme.textSecondary
                font.pixelSize: Theme.fontSmall
                Layout.preferredWidth: 56
            }

            Repeater {
                model: [2, 1]

                Rectangle {
                    required property int modelData
                    Layout.preferredHeight: 24
                    implicitWidth: scopeChipLabel.implicitWidth + 20
                    radius: 12
                    color: page.scope === modelData ? Theme.accent : Theme.cardBackground
                    border.width: page.scope === modelData ? 0 : 1
                    border.color: Theme.inputBorder

                    Text {
                        id: scopeChipLabel
                        anchors.centerIn: parent
                        text: page.scopeLabel(modelData)
                        font.pixelSize: Theme.fontSmall
                        color: page.scope === modelData ? Theme.textOnAccent : Theme.textRegular
                    }

                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: page.selectScope(modelData, parent)
                    }
                }
            }

            Item { Layout.fillWidth: true }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Text {
                text: qsTr("Range")
                color: Theme.textSecondary
                font.pixelSize: Theme.fontSmall
                Layout.preferredWidth: 56
            }

            Repeater {
                model: [
                    { days: 0, label: qsTr("All time") },
                    { days: 30, label: qsTr("30 days") },
                    { days: 90, label: qsTr("90 days") },
                    { days: 365, label: qsTr("1 year") }
                ]

                Rectangle {
                    required property var modelData
                    Layout.preferredHeight: 24
                    implicitWidth: rangeChipLabel.implicitWidth + 20
                    radius: 12
                    color: page.rangeDays === modelData.days ? Theme.accent : Theme.cardBackground
                    border.width: page.rangeDays === modelData.days ? 0 : 1
                    border.color: Theme.inputBorder

                    Text {
                        id: rangeChipLabel
                        anchors.centerIn: parent
                        text: modelData.label
                        font.pixelSize: Theme.fontSmall
                        color: page.rangeDays === modelData.days ? Theme.textOnAccent : Theme.textRegular
                    }

                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: page.selectPresetRange(modelData.days)
                    }
                }
            }

            Rectangle {
                id: customRangeChip
                objectName: "customRangeChip"
                Layout.preferredHeight: 24
                implicitWidth: customChipLabel.implicitWidth + 32
                radius: 12
                color: page.rangeDays < 0 ? Theme.accent : Theme.cardBackground
                border.width: page.rangeDays < 0 ? 0 : 1
                border.color: Theme.inputBorder

                RowLayout {
                    anchors.centerIn: parent
                    spacing: 4

                    Text {
                        id: customChipLabel
                        text: qsTr("Custom")
                        font.pixelSize: Theme.fontSmall
                        color: page.rangeDays < 0 ? Theme.textOnAccent : Theme.textRegular
                    }

                    Text {
                        text: page.customOpen ? "▴" : "▾"
                        font.pixelSize: Theme.fontTiny
                        color: page.rangeDays < 0 ? Theme.textOnAccent : Theme.textSecondary
                    }
                }

                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        if (page.customOpen)
                            page.closeCustomRange()
                        else
                            page.openCustomRange("from", customRangeChip)
                    }
                }
            }

            Item { Layout.fillWidth: true }
        }

    }

    Popup {
        id: pickerPopup
        objectName: "pickerPopup"
        parent: page
        width: Math.min(360, page.width - 32)
        height: 392
        padding: 0
        modal: false
        focus: true
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
        background: null

        onAboutToShow: {
            page.pickerOpen = true
            pickerFilter.forceActiveFocus()
        }
        onAboutToHide: {
            page.pickerOpen = false
            page.commitPicker()
        }

        contentItem: Rectangle {
            radius: Theme.radiusCard
            color: Theme.cardBackground
            border.width: 1
            border.color: Theme.inputBorder

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 12
                spacing: 8

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    Text {
                        text: qsTr("Pick conversations")
                        color: Theme.textRegular
                        font.pixelSize: Theme.fontSmall
                        font.bold: true
                    }

                    Text {
                        text: qsTr("%1 selected").arg(page.draftSelection.length)
                        color: Theme.textSecondary
                        font.pixelSize: Theme.fontTiny
                    }

                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 28
                    radius: Theme.radiusSmall
                    color: Theme.listBackground
                    border.width: 1
                    border.color: pickerFilter.activeFocus ? Theme.accent : Theme.inputBorder

                    TextInput {
                        id: pickerFilter
                        objectName: "pickerFilter"
                        anchors.fill: parent
                        anchors.leftMargin: 8
                        anchors.rightMargin: 8
                        verticalAlignment: TextInput.AlignVCenter
                        color: Theme.textPrimary
                        font.pixelSize: Theme.fontSmall
                        selectByMouse: true
                        onTextChanged: {
                            if (text !== page.pickerQuery)
                                page.pickerQuery = text
                        }
                    }

                    Text {
                        anchors.fill: parent
                        anchors.leftMargin: 8
                        verticalAlignment: Text.AlignVCenter
                        visible: pickerFilter.text.length === 0
                        text: qsTr("Search")
                        color: Theme.textTertiary
                        font.pixelSize: Theme.fontSmall
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    Item {
                        objectName: "pickerSelectAll"
                        Layout.preferredWidth: pickerSelectAllRow.implicitWidth
                        Layout.preferredHeight: 20

                        RowLayout {
                            id: pickerSelectAllRow
                            anchors.verticalCenter: parent.verticalCenter
                            spacing: 6

                            Rectangle {
                                Layout.preferredWidth: 14
                                Layout.preferredHeight: 14
                                Layout.alignment: Qt.AlignVCenter
                                radius: 3
                                opacity: page.pickerVisibleCount > 0 ? 1 : 0.4
                                color: page.pickerAllChecked ? Theme.accent : "transparent"
                                border.width: page.pickerAllChecked ? 0 : 1
                                border.color: Theme.inputBorder

                                Text {
                                    anchors.centerIn: parent
                                    visible: page.pickerAllChecked
                                    text: "✓"
                                    color: Theme.textOnAccent
                                    font.pixelSize: 10
                                }
                            }

                            Text {
                                Layout.alignment: Qt.AlignVCenter
                                text: qsTr("Select all")
                                color: page.pickerVisibleCount > 0 ? Theme.textRegular : Theme.textTertiary
                                font.pixelSize: Theme.fontTiny
                            }
                        }

                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: page.togglePickerSelectAll()
                        }
                    }

                    Item { Layout.fillWidth: true }

                    Rectangle {
                        objectName: "pickerInvertButton"
                        Layout.preferredHeight: 20
                        implicitWidth: invertLabel.implicitWidth + 10
                        radius: 4
                        color: invertArea.containsMouse ? Theme.hoverOverlay : "transparent"

                        Text {
                            id: invertLabel
                            anchors.centerIn: parent
                            text: qsTr("Invert")
                            color: Theme.textSecondary
                            font.pixelSize: Theme.fontTiny
                        }

                        MouseArea {
                            id: invertArea
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: page.invertPickerSelection()
                        }
                    }

                    Rectangle {
                        objectName: "pickerClearButton"
                        Layout.preferredHeight: 20
                        implicitWidth: clearLabel.implicitWidth + 10
                        radius: 4
                        color: clearArea.containsMouse ? Theme.hoverOverlay : "transparent"

                        Text {
                            id: clearLabel
                            anchors.centerIn: parent
                            text: qsTr("Clear")
                            color: Theme.textSecondary
                            font.pixelSize: Theme.fontTiny
                        }

                        MouseArea {
                            id: clearArea
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: page.clearPickerSelection()
                        }
                    }
                }

                ListView {
                    id: pickerList
                    objectName: "pickerList"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: 2
                    model: page.pickerItems(page.pickerQuery)
                    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
                    onContentYChanged: {
                        if (page.pickerOpen)
                            page.pickerScrollY = contentY
                    }

                    delegate: Rectangle {
                        required property var modelData
                        width: pickerList.width
                        height: 34
                        radius: Theme.radiusSmall
                        color: pickerArea.containsMouse ? Theme.hoverOverlay : "transparent"

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 6
                            anchors.rightMargin: 6
                            spacing: 8

                            Rectangle {
                                Layout.preferredWidth: 14
                                Layout.preferredHeight: 14
                                radius: 3
                                color: page.isSelected(modelData.talker) ? Theme.accent : "transparent"
                                border.width: page.isSelected(modelData.talker) ? 0 : 1
                                border.color: Theme.inputBorder

                                Text {
                                    anchors.centerIn: parent
                                    visible: page.isSelected(modelData.talker)
                                    text: "✓"
                                    color: Theme.textOnAccent
                                    font.pixelSize: 10
                                }
                            }

                            Avatar {
                                objectName: "pickerAvatar"
                                diameter: 24
                                userName: modelData.talker
                                displayName: modelData.name.length > 0 ? modelData.name : modelData.talker
                                view: page.view
                            }

                            Text {
                                Layout.fillWidth: true
                                text: modelData.name.length > 0 ? modelData.name : modelData.talker
                                color: Theme.textRegular
                                font.pixelSize: Theme.fontSmall
                                elide: Text.ElideRight
                            }

                            Text {
                                text: page.formatCount(modelData.messageCount)
                                color: Theme.textSecondary
                                font.pixelSize: Theme.fontTiny
                            }
                        }

                        MouseArea {
                            id: pickerArea
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: page.toggleSelection(modelData.talker)
                        }
                    }
                }
            }
        }
    }

    Popup {
        id: customRangePopup
        objectName: "datePickerPopup"
        parent: page
        width: Math.min(340, page.width - 32)
        height: 440
        padding: 0
        modal: false
        focus: true
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
        background: null

        onAboutToShow: page.customOpen = true
        onAboutToHide: {
            page.customOpen = false
            page.customError = ""
        }

        contentItem: Rectangle {
            radius: Theme.radiusCard
            color: Theme.cardBackground
            border.width: 1
            border.color: Theme.inputBorder

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 12
                spacing: 8

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    Text {
                        text: qsTr("Choose dates")
                        color: Theme.textRegular
                        font.pixelSize: Theme.fontSmall
                        font.bold: true
                    }

                    Item { Layout.fillWidth: true }

                    Text {
                        text: qsTr("yyyy-MM-dd")
                        color: Theme.textTertiary
                        font.pixelSize: Theme.fontTiny
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    Rectangle {
                        objectName: "dateFromButton"
                        Layout.fillWidth: true
                        Layout.preferredHeight: 32
                        radius: Theme.radiusSmall
                        color: page.pickTarget === "from" ? Theme.accent : Theme.listBackground
                        border.width: 1
                        border.color: page.pickTarget === "from" ? Theme.accent : Theme.inputBorder

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 8
                            anchors.rightMargin: 8
                            spacing: 6

                            Text {
                                text: qsTr("From")
                                color: page.pickTarget === "from" ? Theme.textOnAccent : Theme.textSecondary
                                font.pixelSize: Theme.fontTiny
                            }

                            Item { Layout.fillWidth: true }

                            Text {
                                text: page.draftFrom
                                color: page.pickTarget === "from" ? Theme.textOnAccent : Theme.textRegular
                                font.pixelSize: Theme.fontSmall
                            }
                        }

                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: page.setPickerTarget("from")
                        }
                    }

                    Rectangle {
                        objectName: "dateToButton"
                        Layout.fillWidth: true
                        Layout.preferredHeight: 32
                        radius: Theme.radiusSmall
                        color: page.pickTarget === "to" ? Theme.accent : Theme.listBackground
                        border.width: 1
                        border.color: page.pickTarget === "to" ? Theme.accent : Theme.inputBorder

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 8
                            anchors.rightMargin: 8
                            spacing: 6

                            Text {
                                text: qsTr("To")
                                color: page.pickTarget === "to" ? Theme.textOnAccent : Theme.textSecondary
                                font.pixelSize: Theme.fontTiny
                            }

                            Item { Layout.fillWidth: true }

                            Text {
                                text: page.draftTo
                                color: page.pickTarget === "to" ? Theme.textOnAccent : Theme.textRegular
                                font.pixelSize: Theme.fontSmall
                            }
                        }

                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: page.setPickerTarget("to")
                        }
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 2

                    Rectangle {
                        Layout.preferredWidth: 28
                        Layout.preferredHeight: 28
                        radius: Theme.radiusSmall
                        color: yearPrev.containsMouse ? Theme.hoverOverlay : "transparent"

                        Text {
                            anchors.centerIn: parent
                            text: "«"
                            color: Theme.textSecondary
                            font.pixelSize: Theme.fontBody
                        }

                        MouseArea {
                            id: yearPrev
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: page.shiftPickerYear(-1)
                        }
                    }

                    Rectangle {
                        Layout.preferredWidth: 28
                        Layout.preferredHeight: 28
                        radius: Theme.radiusSmall
                        color: monthPrev.containsMouse ? Theme.hoverOverlay : "transparent"

                        Text {
                            anchors.centerIn: parent
                            text: "‹"
                            color: Theme.textSecondary
                            font.pixelSize: Theme.fontBody
                        }

                        MouseArea {
                            id: monthPrev
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: page.shiftPickerMonth(-1)
                        }
                    }

                    Text {
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignHCenter
                        text: page.pickYear + "-" + page.pad2(page.pickMonth)
                        color: Theme.textPrimary
                        font.pixelSize: Theme.fontSmall
                        font.bold: true
                    }

                    Rectangle {
                        Layout.preferredWidth: 28
                        Layout.preferredHeight: 28
                        radius: Theme.radiusSmall
                        color: monthNext.containsMouse ? Theme.hoverOverlay : "transparent"

                        Text {
                            anchors.centerIn: parent
                            text: "›"
                            color: Theme.textSecondary
                            font.pixelSize: Theme.fontBody
                        }

                        MouseArea {
                            id: monthNext
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: page.shiftPickerMonth(1)
                        }
                    }

                    Rectangle {
                        Layout.preferredWidth: 28
                        Layout.preferredHeight: 28
                        radius: Theme.radiusSmall
                        color: yearNext.containsMouse ? Theme.hoverOverlay : "transparent"

                        Text {
                            anchors.centerIn: parent
                            text: "»"
                            color: Theme.textSecondary
                            font.pixelSize: Theme.fontBody
                        }

                        MouseArea {
                            id: yearNext
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: page.shiftPickerYear(1)
                        }
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 0

                    Repeater {
                        model: [qsTr("Su"), qsTr("Mo"), qsTr("Tu"), qsTr("We"), qsTr("Th"), qsTr("Fr"), qsTr("Sa")]

                        Text {
                            required property string modelData
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignHCenter
                            text: modelData
                            color: Theme.textTertiary
                            font.pixelSize: Theme.fontTiny
                        }
                    }
                }

                GridLayout {
                    Layout.fillWidth: true
                    columns: 7
                    columnSpacing: 0
                    rowSpacing: 2

                    Repeater {
                        model: page.monthCells(page.pickYear, page.pickMonth)

                        Rectangle {
                            required property var modelData
                            Layout.fillWidth: true
                            Layout.preferredHeight: 30
                            radius: Theme.radiusSmall
                            color: modelData.day === 0 ? "transparent"
                                 : page.isDraftDay(modelData.date) ? Theme.accent
                                 : page.isDraftInRange(modelData.date) ? Theme.hoverOverlay
                                 : "transparent"

                            Text {
                                anchors.centerIn: parent
                                visible: modelData.day > 0
                                text: modelData.day > 0 ? String(modelData.day) : ""
                                color: page.isDraftDay(modelData.date) ? Theme.textOnAccent : Theme.textRegular
                                font.pixelSize: Theme.fontSmall
                            }

                            MouseArea {
                                anchors.fill: parent
                                enabled: modelData.day > 0
                                cursorShape: Qt.PointingHandCursor
                                onClicked: page.pickCustomDate(modelData.date)
                            }
                        }
                    }
                }

                Text {
                    Layout.fillWidth: true
                    visible: page.customError.length > 0
                    text: page.customError
                    color: Theme.danger
                    font.pixelSize: Theme.fontSmall
                    wrapMode: Text.WordWrap
                }

                Item { Layout.fillHeight: true }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    Item { Layout.fillWidth: true }

                    ActionButton {
                        primary: false
                        label: qsTr("Cancel")
                        onClicked: page.closeCustomRange()
                    }

                    ActionButton {
                        primary: true
                        objectName: "dateApplyButton"
                        label: qsTr("Apply")
                        onClicked: page.applyCustomRange(page.draftFrom, page.draftTo)
                    }
                }
            }
        }
    }

    Item {
        id: bodyArea
        objectName: "analyticsBody"
        anchors.top: controls.bottom
        anchors.topMargin: 10
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom

        Rectangle {
            objectName: "emptyCard"
            anchors.centerIn: parent
            width: Math.min(420, bodyArea.width - 80)
            height: emptyColumn.implicitHeight + 44
            radius: Theme.radiusCard
            color: Theme.cardBackground
            visible: page.emptyStateVisible

            ColumnLayout {
                id: emptyColumn
                anchors.centerIn: parent
                width: parent.width - 56
                spacing: 8

                Image {
                    Layout.alignment: Qt.AlignHCenter
                    Layout.preferredWidth: 40
                    Layout.preferredHeight: 40
                    source: "qrc:/icons/ic_analytics_gray.svg"
                    fillMode: Image.PreserveAspectFit
                }

                Text {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    text: qsTr("No statistics yet")
                    color: Theme.textPrimary
                    font.pixelSize: Theme.fontBody
                    font.bold: true
                }

                Text {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    text: {
                        if (page.scope === 1 && page.selection.length === 0)
                            return qsTr("Open the conversation picker and tick the conversations to include.")
                        if (!page.hasReport)
                            return qsTr("Choose the scope and time range, then start the analysis.")
                        return qsTr("No messages were found in the selected range.")
                    }
                    color: Theme.textSecondary
                    font.pixelSize: Theme.fontSmall
                    wrapMode: Text.WordWrap
                }

                ActionButton {
                    objectName: "startAnalysisButton"
                    Layout.alignment: Qt.AlignHCenter
                    Layout.topMargin: 8
                    primary: true
                    visible: !page.hasReport && page.selectionReady
                    label: qsTr("Start analysis")
                    onClicked: page.startAnalysis()
                }
            }
        }

        Text {
            anchors.top: parent.top
            anchors.topMargin: 24
            anchors.horizontalCenter: parent.horizontalCenter
            width: Math.min(560, bodyArea.width - 80)
            horizontalAlignment: Text.AlignHCenter
            visible: page.errorText.length > 0 && !page.busy
            text: page.errorText
            color: Theme.danger
            font.pixelSize: Theme.fontSmall
            wrapMode: Text.WordWrap
        }

        Flickable {
            id: scroller
            objectName: "analyticsScroller"
            anchors.fill: parent
            clip: true
            contentWidth: width
            contentHeight: contentColumn.implicitHeight + 32
            visible: page.reportHasData
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

            ColumnLayout {
                id: contentColumn
                objectName: "analyticsContent"
                width: scroller.width - 40
                x: 20
                y: 4
                spacing: 14

                GridLayout {
                    Layout.fillWidth: true
                    columns: 3
                    columnSpacing: 12
                    rowSpacing: 12

                    Repeater {
                        model: [
                            { title: qsTr("Messages"), value: page.formatCount(page.report.total) },
                            { title: qsTr("Active days"), value: page.formatCount(page.report.activeDays) },
                            { title: qsTr("Conversations"), value: page.formatCount(page.report.conversations) },
                            { title: qsTr("Sent"), value: page.hasReport && page.report.sentAvailable ? page.formatCount(page.report.sent) : "—" },
                            { title: qsTr("Received"), value: page.hasReport && page.report.sentAvailable ? page.formatCount(page.report.received) : "—" },
                            { title: qsTr("Busiest day"), value: page.formatCount(page.report.maxDayCount) }
                        ]

                        Rectangle {
                            required property var modelData
                            Layout.fillWidth: true
                            Layout.preferredHeight: 62
                            radius: Theme.radiusCard
                            color: Theme.cardBackground

                            ColumnLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 14
                                anchors.rightMargin: 14
                                anchors.topMargin: 10
                                anchors.bottomMargin: 10
                                spacing: 2

                                Text {
                                    text: modelData.title
                                    color: Theme.textSecondary
                                    font.pixelSize: Theme.fontSmall
                                    elide: Text.ElideRight
                                    Layout.fillWidth: true
                                }

                                Text {
                                    text: modelData.value
                                    color: Theme.textPrimary
                                    font.pixelSize: Theme.fontHeadline
                                    font.bold: true
                                    elide: Text.ElideRight
                                    Layout.fillWidth: true
                                }
                            }
                        }
                    }
                }

                Text {
                    Layout.fillWidth: true
                    visible: page.hasReport && page.report.sentAvailable === false
                    text: qsTr("The sent and received split needs a sender map that only databases merged by this version contain. Merge the database again from the decrypt page to see it.")
                    color: Theme.textSecondary
                    font.pixelSize: Theme.fontSmall
                    wrapMode: Text.WordWrap
                }

                Rectangle {
                    id: dailyCard
                    objectName: "dailyCard"
                    Layout.fillWidth: true
                    Layout.preferredHeight: 210
                    radius: Theme.radiusCard
                    color: Theme.cardBackground
                    visible: page.dailySeries.length > 0

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 14
                        spacing: 6

                        RowLayout {
                            Layout.fillWidth: true

                            Text {
                                text: qsTr("Daily activity")
                                color: Theme.textPrimary
                                font.pixelSize: Theme.fontBody
                                font.bold: true
                                Layout.fillWidth: true
                            }

                            Text {
                                text: qsTr("peak %1 / day").arg(page.formatCount(page.hasReport ? page.report.maxDayCount : 0))
                                color: Theme.textSecondary
                                font.pixelSize: Theme.fontSmall
                            }
                        }

                        Item {
                            id: dailyPlot
                            Layout.fillWidth: true
                            Layout.fillHeight: true

                            Canvas {
                                id: dailyCanvas
                                anchors.fill: parent
                                property real axisHeight: 18
                                property var series: page.dailySeries
                                property int hoverIndex: page.dailyHoverIndex

                                onSeriesChanged: requestPaint()
                                onHoverIndexChanged: requestPaint()
                                onWidthChanged: requestPaint()
                                onHeightChanged: requestPaint()

                                function plotHeight() {
                                    return Math.max(1, height - axisHeight)
                                }

                                function peakValue() {
                                    var values = series.map(function(item) { return Number(item.count) || 0 })
                                    return page.maxValue(values)
                                }

                                function pointX(index) {
                                    var slot = width / Math.max(1, series.length)
                                    return (index + 0.5) * slot
                                }

                                function pointY(index) {
                                    var item = series[index]
                                    if (item === undefined)
                                        return 0
                                    var peak = peakValue()
                                    return plotHeight() - ((Number(item.count) || 0) / peak) * Math.max(1, plotHeight() - 16)
                                }

                                onPaint: {
                                    var ctx = getContext("2d")
                                    ctx.reset()
                                    ctx.clearRect(0, 0, width, height)
                                    if (series.length === 0 || width <= 0 || height <= 0)
                                        return
                                    var values = series.map(function(item) { return Number(item.count) || 0 })
                                    var peak = page.maxValue(values)
                                    var plotH = plotHeight()
                                    var slot = width / series.length
                                    ctx.beginPath()
                                    ctx.moveTo(0, plotH)
                                    for (var i = 0; i < series.length; ++i) {
                                        var cx = (i + 0.5) * slot
                                        var cy = plotH - (values[i] / peak) * Math.max(1, plotH - 16)
                                        ctx.lineTo(cx, cy)
                                    }
                                    ctx.lineTo(width, plotH)
                                    ctx.closePath()
                                    ctx.fillStyle = "#1A07C160"
                                    ctx.fill()
                                    ctx.beginPath()
                                    ctx.lineWidth = 1.6
                                    ctx.strokeStyle = String(Theme.accent)
                                    ctx.lineJoin = "round"
                                    for (var k = 0; k < series.length; ++k) {
                                        var px = (k + 0.5) * slot
                                        var py = plotH - (values[k] / peak) * Math.max(1, plotH - 16)
                                        if (k === 0)
                                            ctx.moveTo(px, py)
                                        else
                                            ctx.lineTo(px, py)
                                    }
                                    ctx.stroke()
                                    ctx.strokeStyle = String(Theme.hairline)
                                    ctx.lineWidth = 1
                                    ctx.beginPath()
                                    ctx.moveTo(0, plotH - 0.5)
                                    ctx.lineTo(width, plotH - 0.5)
                                    ctx.stroke()
                                    ctx.fillStyle = String(Theme.textTertiary)
                                    ctx.font = "10px sans-serif"
                                    ctx.textBaseline = "middle"
                                    var tickCount = Math.max(2, Math.min(6, Math.floor(width / 96)))
                                    var seen = {}
                                    for (var t = 0; t < tickCount; ++t) {
                                        var fraction = tickCount === 1 ? 0 : t / (tickCount - 1)
                                        var index = Math.round(fraction * (series.length - 1))
                                        if (seen[index] === true)
                                            continue
                                        seen[index] = true
                                        var longSpan = page.hasReport && Number(page.report.activeDays) > 400
                                        var label = page.axisDayLabel(series[index].day, longSpan)
                                        var align = t === 0 ? "left" : (t === tickCount - 1 ? "right" : "center")
                                        var tx = dailyCanvas.pointX(index)
                                        if (align === "left")
                                            tx = 2
                                        else if (align === "right")
                                            tx = width - 2
                                        ctx.textAlign = align
                                        ctx.fillText(label, tx, height - 6)
                                    }
                                    var hover = hoverIndex
                                    if (hover >= 0 && hover < series.length) {
                                        var hx = dailyCanvas.pointX(hover)
                                        var hy = dailyCanvas.pointY(hover)
                                        ctx.strokeStyle = "#6607C160"
                                        ctx.lineWidth = 1
                                        ctx.beginPath()
                                        ctx.moveTo(hx, 0)
                                        ctx.lineTo(hx, plotH)
                                        ctx.stroke()
                                        ctx.beginPath()
                                        ctx.arc(hx, hy, 3.5, 0, Math.PI * 2)
                                        ctx.fillStyle = String(Theme.accent)
                                        ctx.fill()
                                    }
                                }
                            }

                            MouseArea {
                                anchors.fill: parent
                                hoverEnabled: true
                                acceptedButtons: Qt.NoButton
                                onPositionChanged: page.dailyHoverIndex = page.seriesIndexAt(mouse.x, width, dailyCanvas.series.length)
                                onExited: page.dailyHoverIndex = -1
                            }

                            Rectangle {
                                id: dailyTip
                                readonly property var item: page.dailyHoverIndex >= 0 && page.dailyHoverIndex < dailyCanvas.series.length ? dailyCanvas.series[page.dailyHoverIndex] : null
                                visible: dailyTip.item !== null && dailyCanvas.series.length > 0
                                width: dailyTipColumn.implicitWidth + 16
                                height: dailyTipColumn.implicitHeight + 10
                                x: Math.max(2, Math.min(dailyPlot.width - width - 2, dailyCanvas.pointX(page.dailyHoverIndex) - width / 2))
                                y: Math.max(2, dailyCanvas.pointY(page.dailyHoverIndex) - height - 10)
                                radius: 6
                                color: "#DD19191A"
                                z: 10

                                ColumnLayout {
                                    id: dailyTipColumn
                                    anchors.centerIn: parent
                                    spacing: 1

                                    Text {
                                        text: {
                                            if (dailyTip.item === null)
                                                return ""
                                            var start = page.formatDay(dailyTip.item.day)
                                            var end = page.formatDay(dailyTip.item.endDay)
                                            return end.length > 0 && end !== start ? start + " — " + end : start
                                        }
                                        color: "#FFFFFF"
                                        font.pixelSize: Theme.fontTiny
                                        font.bold: true
                                    }

                                    Text {
                                        text: {
                                            if (dailyTip.item === null)
                                                return ""
                                            var text = qsTr("%1 messages").arg(page.formatCount(dailyTip.item.count))
                                            if (dailyTip.item.days > 1)
                                                text += qsTr(" · %1 days").arg(dailyTip.item.days)
                                            return text
                                        }
                                        color: "#D9FFFFFF"
                                        font.pixelSize: Theme.fontTiny
                                    }
                                }
                            }
                        }
                    }
                }

                Rectangle {
                    id: hourlyCard
                    objectName: "hourlyCard"
                    Layout.fillWidth: true
                    Layout.preferredHeight: 190
                    radius: Theme.radiusCard
                    color: Theme.cardBackground
                    visible: page.hourItems.length === 24

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 14
                        spacing: 6

                        RowLayout {
                            Layout.fillWidth: true

                            Text {
                                text: qsTr("Hourly distribution")
                                color: Theme.textPrimary
                                font.pixelSize: Theme.fontBody
                                font.bold: true
                                Layout.fillWidth: true
                            }

                            Text {
                                text: qsTr("peak %1:00").arg(page.hasReport ? page.report.peakHour : 0)
                                color: Theme.textSecondary
                                font.pixelSize: Theme.fontSmall
                            }
                        }

                        Item {
                            id: hourPlot
                            Layout.fillWidth: true
                            Layout.fillHeight: true

                            Canvas {
                                id: hourCanvas
                                anchors.fill: parent
                                property real axisHeight: 16
                                property var series: page.hourItems
                                property int peakHour: page.hasReport ? (Number(page.report.peakHour) || 0) : -1
                                property int hoverIndex: page.hourHoverIndex

                                onSeriesChanged: requestPaint()
                                onPeakHourChanged: requestPaint()
                                onHoverIndexChanged: requestPaint()
                                onWidthChanged: requestPaint()
                                onHeightChanged: requestPaint()

                                function plotHeight() {
                                    return Math.max(1, height - axisHeight)
                                }

                                function peakValue() {
                                    var values = series.map(function(item) { return Number(item.count) || 0 })
                                    return page.maxValue(values)
                                }

                                function slotWidth() {
                                    return width / 24
                                }

                                function pointY(index) {
                                    var item = series[index]
                                    if (item === undefined)
                                        return plotHeight()
                                    var peak = peakValue()
                                    var barHeight = ((Number(item.count) || 0) / peak) * Math.max(1, plotHeight() - 8)
                                    return plotHeight() - barHeight
                                }

                                onPaint: {
                                    var ctx = getContext("2d")
                                    ctx.reset()
                                    ctx.clearRect(0, 0, width, height)
                                    if (series.length !== 24 || width <= 0 || height <= 0)
                                        return
                                    var values = series.map(function(item) { return Number(item.count) || 0 })
                                    var peak = page.maxValue(values)
                                    var plotH = plotHeight()
                                    var slot = slotWidth()
                                    var barWidth = Math.max(2, slot - 3)
                                    for (var i = 0; i < 24; ++i) {
                                        var barHeight = (values[i] / peak) * Math.max(1, plotH - 8)
                                        var x = i * slot + (slot - barWidth) / 2
                                        ctx.fillStyle = i === hoverIndex ? "#5907C160" : (i === peakHour ? String(Theme.accent) : String(Theme.disabledBackground))
                                        ctx.fillRect(x, plotH - barHeight, barWidth, Math.max(1, barHeight))
                                    }
                                    ctx.strokeStyle = String(Theme.hairline)
                                    ctx.lineWidth = 1
                                    ctx.beginPath()
                                    ctx.moveTo(0, plotH - 0.5)
                                    ctx.lineTo(width, plotH - 0.5)
                                    ctx.stroke()
                                    ctx.fillStyle = String(Theme.textTertiary)
                                    ctx.font = "10px sans-serif"
                                    ctx.textBaseline = "middle"
                                    var ticks = [0, 6, 12, 18, 23]
                                    for (var t = 0; t < ticks.length; ++t) {
                                        var hour = ticks[t]
                                        var tx = (hour + 0.5) * slot
                                        var align = "center"
                                        if (hour === 0) {
                                            align = "left"
                                            tx = 2
                                        } else if (hour === 23) {
                                            align = "right"
                                            tx = width - 2
                                        }
                                        ctx.textAlign = align
                                        ctx.fillText(hour + ":00", tx, height - 5)
                                    }
                                }
                            }

                            MouseArea {
                                anchors.fill: parent
                                hoverEnabled: true
                                acceptedButtons: Qt.NoButton
                                onPositionChanged: page.hourHoverIndex = page.seriesIndexAt(mouse.x, width, 24)
                                onExited: page.hourHoverIndex = -1
                            }

                            Rectangle {
                                id: hourTip
                                readonly property var item: page.hourHoverIndex >= 0 && page.hourHoverIndex < hourCanvas.series.length ? hourCanvas.series[page.hourHoverIndex] : null
                                visible: hourTip.item !== null
                                width: hourTipColumn.implicitWidth + 16
                                height: hourTipColumn.implicitHeight + 10
                                x: Math.max(2, Math.min(hourPlot.width - width - 2, (page.hourHoverIndex + 0.5) * hourCanvas.slotWidth() - width / 2))
                                y: Math.max(2, hourCanvas.pointY(page.hourHoverIndex) - height - 10)
                                radius: 6
                                color: "#DD19191A"
                                z: 10

                                ColumnLayout {
                                    id: hourTipColumn
                                    anchors.centerIn: parent
                                    spacing: 1

                                    Text {
                                        text: page.hourHoverIndex < 0 ? "" : qsTr("%1:00 - %2:00").arg(page.hourHoverIndex).arg((page.hourHoverIndex + 1) % 24)
                                        color: "#FFFFFF"
                                        font.pixelSize: Theme.fontTiny
                                        font.bold: true
                                    }

                                    Text {
                                        text: hourTip.item === null ? "" : qsTr("%1 messages").arg(page.formatCount(hourTip.item.count))
                                        color: "#D9FFFFFF"
                                        font.pixelSize: Theme.fontTiny
                                    }
                                }
                            }
                        }
                    }
                }

                Rectangle {
                    objectName: "typesCard"
                    Layout.fillWidth: true
                    Layout.preferredHeight: typeColumn.implicitHeight + 28
                    radius: Theme.radiusCard
                    color: Theme.cardBackground
                    visible: page.hasReport && page.report.types !== undefined && page.report.types.length > 0

                    ColumnLayout {
                        id: typeColumn
                        anchors.fill: parent
                        anchors.margins: 14
                        spacing: 8

                        Text {
                            text: qsTr("Message types")
                            color: Theme.textPrimary
                            font.pixelSize: Theme.fontBody
                            font.bold: true
                        }

                        Repeater {
                            model: page.hasReport && page.report.types !== undefined ? page.report.types.slice(0, 8) : []

                            RowLayout {
                                required property var modelData
                                Layout.fillWidth: true
                                spacing: 10

                                Text {
                                    Layout.preferredWidth: 104
                                    text: page.typeName(modelData.type)
                                    color: Theme.textRegular
                                    font.pixelSize: Theme.fontSmall
                                    elide: Text.ElideRight
                                }

                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 8
                                    radius: 4
                                    color: Theme.panelBackground

                                    Rectangle {
                                        width: parent.width * (page.report.total > 0 ? modelData.count / page.report.total : 0)
                                        height: parent.height
                                        radius: parent.radius
                                        color: Theme.accent
                                    }
                                }

                                Text {
                                    Layout.preferredWidth: 64
                                    text: page.formatCount(modelData.count)
                                    color: Theme.textSecondary
                                    font.pixelSize: Theme.fontSmall
                                    horizontalAlignment: Text.AlignRight
                                }
                            }
                        }
                    }
                }

                Rectangle {
                    objectName: "keywordsCard"
                    Layout.fillWidth: true
                    Layout.preferredHeight: keywordColumn.implicitHeight + 28
                    radius: Theme.radiusCard
                    color: Theme.cardBackground
                    visible: page.hasReport && page.includeKeywords && page.report.keywordsAvailable === true && page.keywordItems.length > 0

                    ColumnLayout {
                        id: keywordColumn
                        anchors.fill: parent
                        anchors.margins: 14
                        spacing: 10

                        RowLayout {
                            Layout.fillWidth: true

                            Text {
                                text: qsTr("High-frequency words")
                                color: Theme.textPrimary
                                font.pixelSize: Theme.fontBody
                                font.bold: true
                                Layout.fillWidth: true
                            }

                            Text {
                                visible: page.hasReport && page.report.keywordsTruncated === true
                                text: qsTr("partial scan")
                                color: Theme.textTertiary
                                font.pixelSize: Theme.fontTiny
                            }
                        }

                        Flow {
                            Layout.fillWidth: true
                            spacing: 8

                            Repeater {
                                model: page.keywordItems.slice(0, 40)

                                Rectangle {
                                    required property var modelData
                                    height: 24
                                    width: wordLabel.implicitWidth + 18
                                    radius: 12
                                    color: Theme.panelBackground

                                    Text {
                                        id: wordLabel
                                        anchors.centerIn: parent
                                        text: modelData.word
                                        color: Theme.textRegular
                                        font.pixelSize: Theme.fontSmall
                                    }

                                    MouseArea {
                                        anchors.fill: parent
                                        hoverEnabled: true
                                        cursorShape: Qt.PointingHandCursor
                                        ToolTip.visible: containsMouse
                                        ToolTip.text: qsTr("%1 occurrences").arg(page.formatCount(modelData.count))
                                    }
                                }
                            }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 1
                            color: Theme.hairline
                        }

                        Text {
                            text: qsTr("Word cloud")
                            color: Theme.textSecondary
                            font.pixelSize: Theme.fontSmall
                        }

                        Canvas {
                            id: cloudCanvas
                            objectName: "wordCloud"
                            Layout.fillWidth: true
                            Layout.preferredHeight: 210
                            property var keywordItems: page.keywordItems
                            onWidthChanged: requestPaint()
                            onHeightChanged: requestPaint()
                            onKeywordItemsChanged: requestPaint()
                            onVisibleChanged: {
                                if (visible)
                                    requestPaint()
                            }

                            onPaint: {
                                var ctx = getContext("2d")
                                ctx.reset()
                                ctx.clearRect(0, 0, width, height)
                                var items = keywordItems
                                if (items.length === 0 || width <= 0 || height <= 0)
                                    return
                                var palette = ["#07C160", "#16A34A", "#2FA36B", "#0E9F6E", "#4CAF50", "#5FB878", "#34A853", "#7DC4A0"]
                                var candidates = items.slice(0, 60)
                                var peak = page.maxValue(candidates.map(function(item) { return item.count }))
                                var placed = []
                                var centerX = width / 2
                                var centerY = height / 2
                                for (var i = 0; i < candidates.length; ++i) {
                                    var weight = Math.sqrt(Math.max(0, Number(candidates[i].count) || 0) / peak)
                                    var size = Math.round(12 + weight * 24)
                                    var word = String(candidates[i].word || "")
                                    if (word.length === 0)
                                        continue
                                    ctx.font = size + "px sans-serif"
                                    var wordWidth = ctx.measureText(word).width
                                    var wordHeight = size * 1.16
                                    var spot = null
                                    for (var step = 0; step < 520; ++step) {
                                        var angle = step * 0.42
                                        var radius = 3.0 * Math.pow(angle, 1.28)
                                        var x = centerX + Math.cos(angle) * radius - wordWidth / 2
                                        var y = centerY + Math.sin(angle) * radius * 0.58 - wordHeight / 2
                                        if (x < 4 || y < 4 || x + wordWidth > width - 4 || y + wordHeight > height - 4)
                                            continue
                                        var blocked = false
                                        for (var j = 0; j < placed.length; ++j) {
                                            var other = placed[j]
                                            if (x < other.x + other.width + 6 && x + wordWidth + 6 > other.x && y < other.y + other.height + 4 && y + wordHeight + 4 > other.y) {
                                                blocked = true
                                                break
                                            }
                                        }
                                        if (!blocked) {
                                            spot = { x: x, y: y }
                                            break
                                        }
                                    }
                                    if (spot === null)
                                        continue
                                    placed.push({ word: word, x: spot.x, y: spot.y, width: wordWidth, height: wordHeight, size: size, color: palette[i % palette.length] })
                                }
                                for (var k = 0; k < placed.length; ++k) {
                                    var entry = placed[k]
                                    ctx.font = entry.size + "px sans-serif"
                                    ctx.textAlign = "left"
                                    ctx.textBaseline = "top"
                                    ctx.fillStyle = entry.color
                                    ctx.fillText(entry.word, entry.x, entry.y)
                                }
                            }
                        }
                    }
                }

                Rectangle {
                    objectName: "topCard"
                    Layout.fillWidth: true
                    Layout.preferredHeight: topColumn.implicitHeight + 28
                    Layout.bottomMargin: 20
                    radius: Theme.radiusCard
                    color: Theme.cardBackground
                    visible: page.hasReport && page.report.topConversations !== undefined && page.report.topConversations.length > 0

                    ColumnLayout {
                        id: topColumn
                        anchors.fill: parent
                        anchors.margins: 14
                        spacing: 6

                        Text {
                            text: qsTr("Busiest conversations")
                            color: Theme.textPrimary
                            font.pixelSize: Theme.fontBody
                            font.bold: true
                        }

                        Repeater {
                            model: page.hasReport && page.report.topConversations !== undefined ? page.report.topConversations.slice(0, 10) : []

                            Rectangle {
                                required property var modelData
                                Layout.fillWidth: true
                                height: 34
                                radius: Theme.radiusSmall
                                color: rowArea.containsMouse ? Theme.panelBackground : "transparent"

                                RowLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: 6
                                    anchors.rightMargin: 6
                                    spacing: 10

                                    Avatar {
                                        objectName: "topConversationAvatar"
                                        diameter: 24
                                        userName: modelData.talker
                                        displayName: modelData.name.length > 0 ? modelData.name : modelData.talker
                                        view: page.view
                                    }

                                    Text {
                                        Layout.preferredWidth: 168
                                        text: modelData.name.length > 0 ? modelData.name : modelData.talker
                                        color: Theme.textPrimary
                                        font.pixelSize: Theme.fontSmall
                                        elide: Text.ElideRight
                                    }

                                    Rectangle {
                                        Layout.fillWidth: true
                                        Layout.preferredHeight: 6
                                        radius: 3
                                        color: Theme.panelBackground

                                        Rectangle {
                                            width: Math.max(2, parent.width * (Number(modelData.share) || 0))
                                            height: parent.height
                                            radius: parent.radius
                                            color: Theme.accent
                                        }
                                    }

                                    Text {
                                        Layout.preferredWidth: 64
                                        text: page.formatCount(modelData.count)
                                        color: Theme.textSecondary
                                        font.pixelSize: Theme.fontSmall
                                        horizontalAlignment: Text.AlignRight
                                    }
                                }

                                MouseArea {
                                    id: rowArea
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: page.conversationRequested(modelData.talker)
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    Rectangle {
        id: loadingOverlay
        objectName: "analyticsLoadingOverlay"
        anchors.fill: parent
        z: 200
        visible: page.busy
        radius: page.shellRadius
        color: Qt.rgba(0, 0, 0, 0.24)

        MouseArea {
            anchors.fill: parent
            hoverEnabled: true
            acceptedButtons: Qt.AllButtons
        }

        Rectangle {
            anchors.centerIn: parent
            width: 280
            height: loadingColumn.implicitHeight + 44
            radius: Theme.radiusCard
            color: Theme.cardBackground
            border.width: 1
            border.color: Theme.inputBorder

            ColumnLayout {
                id: loadingColumn
                anchors.centerIn: parent
                width: parent.width - 40
                spacing: 12

                BusyIndicator {
                    objectName: "analyticsLoadingIndicator"
                    Layout.alignment: Qt.AlignHCenter
                    Layout.preferredWidth: 36
                    Layout.preferredHeight: 36
                    running: loadingOverlay.visible
                }

                Text {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    text: qsTr("Scanning messages…")
                    color: Theme.textPrimary
                    font.pixelSize: Theme.fontBody
                    font.bold: true
                }
            }
        }
    }
}
