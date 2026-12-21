import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../components"
import "../js/analyticsformat.js" as AnalyticsFormat
import "../theme"

Rectangle {
    id: page
    property var view: null
    property var imageExporter: null
    property real shellRadius: 0
    property real windowMargin: 0
    property int scope: 2
    property int rangeDays: 0
    property bool includeKeywords: true
    property bool includeEmojis: true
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
    property bool shareDialogOpen: false
    property string shareMessage: ""
    property bool shareMessageIsError: false
    property int shareCaptureAttempts: 0

    readonly property var report: view !== null ? view.analyticsReport : ({})
    readonly property bool busy: view !== null && view.analyticsBusy
    readonly property string errorText: view !== null ? view.analyticsError : ""
    readonly property bool hasReport: report !== undefined && report !== null && typeof report === "object" && report.hasOwnProperty("total")
    readonly property bool reportHasData: page.hasReport && page.selectionReady && Number(page.report.total) > 0
    readonly property bool selectionReady: page.scope !== 1 || page.selection.length > 0
    readonly property bool emptyStateVisible: !page.busy && page.errorText.length === 0
        && (!page.selectionReady || !page.hasReport || !page.reportHasData)
    readonly property var keywordItems: page.hasReport && page.report.keywords !== undefined && page.report.keywords !== null ? page.report.keywords : []
    readonly property var emojiItems: page.hasReport && page.report.emojis !== undefined && page.report.emojis !== null ? page.report.emojis : []
    readonly property var dailySeries: page.hasReport && page.report.days !== undefined ? page.bucketDays(page.report.days, 160) : []
    readonly property var hourItems: page.hasReport && page.report.hours !== undefined && page.report.hours.length === 24 ? page.report.hours : []
    readonly property bool shareBusy: page.imageExporter !== null && page.imageExporter.busy === true
    readonly property bool shareHasImage: page.imageExporter !== null && page.imageExporter.hasImage === true
    readonly property url shareImageUrl: page.imageExporter !== null ? page.imageExporter.imageUrl : ""
    readonly property string shareErrorKey: page.imageExporter !== null && page.imageExporter.errorKey !== undefined
        ? page.imageExporter.errorKey : "none"
    readonly property string shareErrorText: page.shareErrorMessage(page.shareErrorKey)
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
        return AnalyticsFormat.formatCount(value)
    }

    function formatDay(value) {
        return AnalyticsFormat.formatDay(value)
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

    function shareErrorMessage(key) {
        switch (String(key)) {
        case "noImage": return qsTr("No image available")
        case "captureFailed": return qsTr("Failed to generate image")
        case "invalidTargetSize": return qsTr("Image is too large")
        case "clipboardUnavailable": return qsTr("Clipboard is unavailable")
        case "invalidFileUrl": return qsTr("Invalid save location")
        case "unsupportedFormat": return qsTr("Only PNG images are supported")
        case "writeFailed": return qsTr("Failed to save image")
        default: return ""
        }
    }

    function openSharePreview() {
        if (!page.reportHasData || page.imageExporter === null)
            return
        page.shareMessage = ""
        page.shareMessageIsError = false
        page.shareCaptureAttempts = 0
        page.shareDialogOpen = true
        shareDialog.open()
        shareCaptureTimer.restart()
    }

    function captureSharePreview() {
        if (!page.shareDialogOpen || page.imageExporter === null)
            return
        if (page.includeKeywords && page.keywordItems.length > 0 && !reportContent.wordCloudPainted) {
            reportContent.requestWordCloudRepaint()
            if (++page.shareCaptureAttempts < 40) {
                shareCaptureTimer.restart()
                return
            }
        }
        if (reportSurface.height <= 0 || reportSurface.width <= 0) {
            if (++page.shareCaptureAttempts < 20) {
                shareCaptureTimer.restart()
                return
            }
            page.shareMessage = page.shareErrorMessage("captureFailed")
            page.shareMessageIsError = true
            return
        }
        if (page.imageExporter.busy === true) {
            if (++page.shareCaptureAttempts < 20) {
                shareCaptureTimer.restart()
                return
            }
            page.shareMessage = page.shareErrorMessage("captureFailed")
            page.shareMessageIsError = true
            return
        }
        var targetWidth = Math.max(960, Math.ceil(reportSurface.width))
        var targetHeight = Math.ceil(reportSurface.height * targetWidth / reportSurface.width)
        page.imageExporter.capture(reportSurface, Qt.size(targetWidth, targetHeight))
    }

    function finishShareClose() {
        page.shareDialogOpen = false
        page.shareCaptureAttempts = 0
        shareCaptureTimer.stop()
        if (page.imageExporter !== null)
            page.imageExporter.clear()
        page.shareMessage = ""
        page.shareMessageIsError = false
    }

    function copyShareImage() {
        if (page.imageExporter === null)
            return
        if (page.imageExporter.copyToClipboard()) {
            page.shareMessage = qsTr("Image copied to clipboard")
            page.shareMessageIsError = false
        } else {
            page.shareMessage = page.shareErrorMessage(page.shareErrorKey)
            page.shareMessageIsError = true
        }
    }

    function saveShareImage(fileUrl) {
        if (page.imageExporter === null)
            return
        if (page.imageExporter.saveToFile(fileUrl)) {
            page.shareMessage = qsTr("Image saved")
            page.shareMessageIsError = false
        } else {
            page.shareMessage = page.shareErrorMessage(page.shareErrorKey)
            page.shareMessageIsError = true
        }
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

    function requestRefresh() {
        if (view === null)
            return
        var payload = { scope: page.scope, includeKeywords: page.includeKeywords, keywordLimit: 60,
                        includeEmojis: page.includeEmojis, emojiLimit: 60, topLimit: 20 }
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
            if (page.shareDialogOpen)
                shareDialog.close()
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

            IconButton {
                objectName: "shareButton"
                accessibleName: qsTr("Share analytics image")
                source: "qrc:/icons/ic_share.svg"
                iconSize: 18
                boxSize: 30
                opacity: enabled ? 1 : 0.35
                enabled: page.reportHasData && !page.busy && !page.emptyStateVisible && page.imageExporter !== null
                onClicked: page.openSharePreview()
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

                    ClickArea {
                        accessibleName: page.scopeLabel(modelData)
                        accessibleRole: Accessible.RadioButton
                        accessibleCheckable: true
                        accessibleChecked: page.scope === modelData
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

                    ClickArea {
                        accessibleName: modelData.label
                        accessibleRole: Accessible.RadioButton
                        accessibleCheckable: true
                        accessibleChecked: page.rangeDays === modelData.days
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

                ClickArea {
                    accessibleName: qsTr("Custom date range")
                    accessibleDescription: page.customOpen ? qsTr("Expanded") : qsTr("Collapsed")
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

                        ClickArea {
                            accessibleName: qsTr("Select all conversations")
                            accessibleRole: Accessible.CheckBox
                            accessibleCheckable: true
                            accessibleChecked: page.pickerAllChecked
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

                        ClickArea {
                            id: invertArea
                            accessibleName: qsTr("Invert selection")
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

                        ClickArea {
                            id: clearArea
                            accessibleName: qsTr("Clear selection")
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

                        ClickArea {
                            id: pickerArea
                            accessibleName: modelData.name.length > 0 ? modelData.name : modelData.talker
                            accessibleDescription: qsTr("%1 messages").arg(page.formatCount(modelData.messageCount))
                            accessibleRole: Accessible.CheckBox
                            accessibleCheckable: true
                            accessibleChecked: page.isSelected(modelData.talker)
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

                        ClickArea {
                            accessibleName: qsTr("Start date: %1").arg(page.draftFrom)
                            accessibleRole: Accessible.RadioButton
                            accessibleCheckable: true
                            accessibleChecked: page.pickTarget === "from"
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

                        ClickArea {
                            accessibleName: qsTr("End date: %1").arg(page.draftTo)
                            accessibleRole: Accessible.RadioButton
                            accessibleCheckable: true
                            accessibleChecked: page.pickTarget === "to"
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

                        ClickArea {
                            id: yearPrev
                            accessibleName: qsTr("Previous year")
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

                        ClickArea {
                            id: monthPrev
                            accessibleName: qsTr("Previous month")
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

                        ClickArea {
                            id: monthNext
                            accessibleName: qsTr("Next month")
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

                        ClickArea {
                            id: yearNext
                            accessibleName: qsTr("Next year")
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

                            ClickArea {
                                accessibleName: qsTr("Select %1").arg(modelData.date)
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
            contentHeight: reportSurface.height
            visible: page.reportHasData
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

            Rectangle {
                id: reportSurface
                objectName: "analyticsReportSurface"
                width: scroller.width
                height: contentColumn.implicitHeight + 32
                color: page.color

                ColumnLayout {
                    id: contentColumn
                    objectName: "analyticsContent"
                    width: parent.width - 40
                    x: 20
                    y: 4
                    spacing: 14

                    AnalyticsReportContent {
                        id: reportContent
                        Layout.fillWidth: true
                        report: page.report
                        hasReport: page.hasReport
                        includeKeywords: page.includeKeywords
                        includeEmojis: page.includeEmojis
                        view: page.view
                        dailySeries: page.dailySeries
                        hourItems: page.hourItems
                        keywordItems: page.keywordItems
                        emojiItems: page.emojiItems
                        onConversationRequested: function(talker) {
                            page.conversationRequested(talker)
                        }
                    }
                }
            }
        }
    }

    Timer {
        id: shareCaptureTimer
        objectName: "shareCaptureTimer"
        interval: 50
        repeat: false
        onTriggered: page.captureSharePreview()
    }

    Connections {
        target: page.imageExporter
        function onCaptureFinished(success) {
            if (!page.shareDialogOpen)
                return
            if (success) {
                page.shareMessage = ""
                page.shareMessageIsError = false
            } else {
                page.shareMessage = page.shareErrorMessage(page.shareErrorKey)
                page.shareMessageIsError = true
            }
        }
    }

    AnalyticsShareDialog {
        id: shareDialog
        objectName: "shareDialog"
        shellRadius: page.shellRadius
        windowMargin: page.windowMargin
        imageSource: page.shareImageUrl
        busy: page.shareBusy
        hasImage: page.shareHasImage
        errorText: page.shareErrorText
        message: page.shareMessage
        messageIsError: page.shareMessageIsError
        onCopyRequested: page.copyShareImage()
        onSaveRequested: function(fileUrl) {
            page.saveShareImage(fileUrl)
        }
        onDismissed: page.finishShareClose()
    }

    Rectangle {
        id: loadingOverlay
        objectName: "analyticsLoadingOverlay"
        anchors.fill: parent
        z: 200
        visible: page.busy
        radius: page.shellRadius
        color: Qt.rgba(0, 0, 0, 0.24)

        ClickArea {
            anchors.fill: parent
            keyboardFocusable: false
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
