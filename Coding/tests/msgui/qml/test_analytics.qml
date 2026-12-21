import QtQuick
import QtTest
import "../../../msgui/resource/qml/pages"

TestCase {
    id: testCase
    name: "AnalyticsPage"
    when: windowShown
    visible: true
    width: 900
    height: 720

    QtObject {
        id: stub
        property string currentTalker: "wxid_alice"
        property var analyticsReport: ({})
        property bool analyticsBusy: false
        property string analyticsError: ""
        property int avatarRevision: 0
        property var requestedAvatars: []
        property var conversations: [
            { talker: "team@chatroom", name: "Team", hidden: false, messageCount: 42 },
            { talker: "wxid_alice", name: "Alice", hidden: false, messageCount: 900 },
            { talker: "gh_hidden", name: "Hidden Service", hidden: true, messageCount: 5 }
        ]
        property var requests: []

        function buildAnalytics(request) {
            requests = requests.concat([request])
        }

        function cancelAnalytics() {
        }

        function requestAvatar(userName) {
            requestedAvatars = requestedAvatars.concat([userName])
        }
    }

    QtObject {
        id: exporterStub
        property bool busy: false
        property bool hasImage: false
        property url imageUrl: ""
        property string errorKey: "none"
        property int captureCount: 0
        property int captureWidth: 0
        property int captureHeight: 0
        property var captureItem: null
        property int copyCount: 0
        property string savedUrl: ""
        property bool captureSucceeds: true
        property bool copySucceeds: true
        property bool saveSucceeds: true
        property string sampleImageUrl: "qrc:/icons/wechat.png"
        signal captureFinished(bool success)

        function capture(item, targetSize) {
            captureCount += 1
            captureWidth = targetSize.width
            captureHeight = targetSize.height
            captureItem = item
            busy = true
            if (captureSucceeds) {
                hasImage = true
                imageUrl = sampleImageUrl
                errorKey = "none"
            } else {
                hasImage = false
                errorKey = "captureFailed"
            }
            busy = false
            captureFinished(captureSucceeds)
            return captureSucceeds
        }

        function copyToClipboard() {
            copyCount += 1
            if (!copySucceeds) {
                errorKey = "clipboardUnavailable"
                return false
            }
            errorKey = "none"
            return true
        }

        function saveToFile(fileUrl) {
            savedUrl = String(fileUrl)
            if (!saveSucceeds) {
                errorKey = "writeFailed"
                return false
            }
            errorKey = "none"
            return true
        }

        function clear() {
            busy = false
            hasImage = false
            imageUrl = ""
            errorKey = "none"
        }

        function reset() {
            captureCount = 0
            captureWidth = 0
            captureHeight = 0
            captureItem = null
            copyCount = 0
            savedUrl = ""
            captureSucceeds = true
            copySucceeds = true
            saveSucceeds = true
            clear()
        }
    }

    AnalyticsPage {
        id: page
        anchors.fill: parent
        view: stub
        imageExporter: exporterStub
    }

    function reportWithDays() {
        return ({
            talker: "wxid_alice",
            total: 120,
            activeDays: 4,
            conversations: 2,
            sent: 70,
            received: 50,
            sentAvailable: true,
            maxDayCount: 40,
            peakHour: 9,
            hours: [
                { hour: 0, count: 1 }, { hour: 1, count: 2 }, { hour: 2, count: 3 }, { hour: 3, count: 4 },
                { hour: 4, count: 5 }, { hour: 5, count: 6 }, { hour: 6, count: 7 }, { hour: 7, count: 8 },
                { hour: 8, count: 9 }, { hour: 9, count: 40 }, { hour: 10, count: 11 }, { hour: 11, count: 12 },
                { hour: 12, count: 13 }, { hour: 13, count: 14 }, { hour: 14, count: 15 }, { hour: 15, count: 16 },
                { hour: 16, count: 17 }, { hour: 17, count: 18 }, { hour: 18, count: 19 }, { hour: 19, count: 20 },
                { hour: 20, count: 21 }, { hour: 21, count: 22 }, { hour: 22, count: 23 }, { hour: 23, count: 24 }
            ],
            days: [
                { day: 20240101, count: 6 }, { day: 20240102, count: 9 },
                { day: 20240103, count: 24 }, { day: 20240104, count: 10 }
            ],
            types: [{ type: 1, count: 100 }, { type: 2, count: 20 }],
            keywords: [{ word: "hello", count: 50 }, { word: "world", count: 12 }],
            keywordsAvailable: true,
            keywordsTruncated: false,
            emojis: [],
            emojisAvailable: true,
            emojisTruncated: false,
            topConversations: [{ talker: "wxid_alice", name: "Alice", count: 70, share: 0.58 }]
        })
    }

    function byName(parentItem, name) {
        if (parentItem === null || parentItem === undefined)
            return null
        var entries = parentItem.children ? parentItem.children : []
        if (parentItem.resources)
            entries = entries.concat(parentItem.resources)
        for (var i = 0; i < entries.length; ++i) {
            var child = entries[i]
            if (child.objectName === name)
                return child
            var found = byName(child, name)
            if (found !== null)
                return found
        }
        return null
    }

    function init() {
        stub.currentTalker = "wxid_alice"
        stub.analyticsReport = ({})
        stub.analyticsBusy = false
        stub.analyticsError = ""
        stub.requests = []
        stub.requestedAvatars = []
        page.closePicker(false)
        page.closeCustomRange()
        page.selection = []
        page.draftSelection = []
        page.scope = 2
        page.rangeDays = 0
        page.includeKeywords = true
        page.includeEmojis = true
        page.customFrom = ""
        page.customTo = ""
        page.customOpen = false
        page.pickerOpen = false
        page.pickerDirty = false
        page.scopeChangePending = false
        page.analysisStarted = true
        page.pickerQuery = ""
        page.pickerScrollY = 0
        page.customError = ""
        page.draftFrom = ""
        page.draftTo = ""
        page.pickTarget = "from"
        page.pickYear = 2024
        page.pickMonth = 1
        page.windowMargin = 0
        page.shellRadius = 0
        exporterStub.reset()
        page.shareMessage = ""
        page.shareMessageIsError = false
        var shareDialog = byName(page, "shareDialog")
        if (shareDialog !== null)
            shareDialog.close()
        page.shareDialogOpen = false
    }

    function test_formatCount() {
        compare(page.formatCount(0), "0")
        compare(page.formatCount(999), "999")
        compare(page.formatCount(1000), "1,000")
        compare(page.formatCount(1234567), "1,234,567")
        compare(page.formatCount(42.7), "43")
    }

    function test_formatDay() {
        compare(page.formatDay(20240105), "2024-01-05")
        compare(page.formatDay(0), "")
        compare(page.formatDay(99991231), "9999-12-31")
        compare(page.formatDay("2025-09-09"), "2025-09-09")
        compare(page.formatDay(""), "")
    }

    function test_axisDayLabel() {
        var content = byName(page, "analyticsReportContent")
        verify(content !== null)
        compare(content.axisDayLabel("2024-01-05", false), "01-05")
        compare(content.axisDayLabel("2024-01-05", true), "2024-01")
        compare(content.axisDayLabel(20240105, false), "01-05")
        compare(content.axisDayLabel(0, true), "")
    }

    function test_parseDay() {
        var stamp = page.parseDay("2024-01-05")
        verify(stamp > 0)
        compare(page.parseDay("2024/1/5"), stamp)
        compare(page.parseDay("2024-02-30"), -1)
        compare(page.parseDay("2024-13-01"), -1)
        compare(page.parseDay("garbage"), -1)
        compare(page.parseDay(""), -1)
        compare(page.endOfDay("2024-01-05"), stamp + 86399)
        compare(page.endOfDay("nope"), -1)
    }

    function test_customRangeValidation() {
        verify(!page.applyCustomRange("", "2024-01-05"))
        compare(page.customError.length > 0, true)
        verify(!page.applyCustomRange("2024-01-05", "2024-01-04"))
        compare(page.customError.length > 0, true)
        verify(page.applyCustomRange("2024-01-05", "2024-01-09"))
        compare(page.customFrom, "2024-01-05")
        compare(page.customTo, "2024-01-09")
        compare(page.rangeDays, -1)
        compare(page.customError, "")
        compare(page.rangeSummary(), "2024-01-05 — 2024-01-09")
    }

    function test_maxValue() {
        var content = byName(page, "analyticsReportContent")
        verify(content !== null)
        compare(content.maxValue([]), 1)
        compare(content.maxValue([3, 9, 2]), 9)
        compare(content.maxValue(null), 1)
    }

    function test_bucketDays() {
        var days = [
            { day: 20240101, count: 6 }, { day: 20240102, count: 9 },
            { day: 20240103, count: 24 }, { day: 20240104, count: 10 }
        ]
        var buckets = page.bucketDays(days, 4)
        compare(buckets.length, 4)
        compare(buckets[0].count, 6)
        compare(buckets[1].count, 9)
        compare(buckets[2].count, 24)
        compare(buckets[3].count, 10)
        compare(buckets[0].days, 1)
        compare(buckets[0].endDay, 20240101)
    }

    function test_bucketDaysGroupsLargeSeries() {
        var days = []
        for (var i = 0; i < 400; ++i)
            days.push({ day: 20240101 + 0, count: 1 })
        var buckets = page.bucketDays(days, 160)
        compare(buckets.length <= 160, true)
        var total = 0
        for (var j = 0; j < buckets.length; ++j)
            total += buckets[j].count
        compare(total, 400)
    }

    function test_seriesIndexAt() {
        var content = byName(page, "analyticsReportContent")
        verify(content !== null)
        compare(content.seriesIndexAt(0, 100, 4), 0)
        compare(content.seriesIndexAt(99, 100, 4), 3)
        compare(content.seriesIndexAt(50, 100, 1), 0)
        compare(content.seriesIndexAt(-20, 100, 4), 0)
        compare(content.seriesIndexAt(400, 100, 4), 3)
    }

    function test_typeName() {
        var content = byName(page, "analyticsReportContent")
        verify(content !== null)
        compare(content.typeName(1), "Text")
        compare(content.typeName(2), "Images")
        compare(content.typeName(18), "System Notices")
        compare(content.typeName(200), "Other")
    }

    function test_pickerItems() {
        var all = page.pickerItems("")
        compare(all.length, 2)
        var filtered = page.pickerItems("ali")
        compare(filtered.length, 1)
        compare(filtered[0].talker, "wxid_alice")
        var byTalker = page.pickerItems("team@")
        compare(byTalker.length, 1)
    }

    function test_scopeLabelReflectsSelection() {
        stub.requests = []
        page.scope = 1
        page.selection = ["wxid_alice", "team@chatroom"]
        compare(page.scopeLabel(1), "Selected (2)")
        page.toggleSelection("wxid_alice")
        compare(page.selection.length, 1)
        compare(stub.requests.length, 1)
        compare(stub.requests[0].talkers.length, 1)
        compare(stub.requests[0].scope, 1)
    }

    function test_requestRefreshAllScopeHasNoTimeWindow() {
        stub.requests = []
        page.scope = 2
        page.rangeDays = 0
        page.requestRefresh()
        compare(stub.requests.length, 1)
        compare(stub.requests[0].scope, 2)
        compare(stub.requests[0].includeKeywords, true)
        compare(stub.requests[0].keywordLimit, 60)
        compare(stub.requests[0].includeEmojis, true)
        compare(stub.requests[0].emojiLimit, 60)
        compare(stub.requests[0].hasOwnProperty("fromTime"), false)
        compare(stub.requests[0].hasOwnProperty("toTime"), false)
    }

    function test_requestRefreshCanDisableEmojis() {
        stub.requests = []
        page.includeEmojis = false
        page.requestRefresh()
        compare(stub.requests.length, 1)
        compare(stub.requests[0].includeEmojis, false)
        compare(stub.requests[0].emojiLimit, 60)
    }

    function test_requestRefreshPresetRangeSetsFromTime() {
        stub.requests = []
        page.scope = 2
        page.selectPresetRange(30)
        compare(stub.requests.length, 1)
        var from = Number(stub.requests[0].fromTime)
        verify(from > 0)
        var expected = Math.round(Date.now() / 1000) - 30 * 86400
        verify(Math.abs(from - expected) < 120)
        compare(stub.requests[0].hasOwnProperty("toTime"), false)
    }

    function test_requestRefreshCustomRangeSetsBothBounds() {
        stub.requests = []
        page.scope = 2
        page.customFrom = "2024-01-05"
        page.customTo = "2024-01-09"
        page.rangeDays = -1
        page.requestRefresh()
        compare(stub.requests.length, 1)
        compare(Number(stub.requests[0].fromTime), page.parseDay("2024-01-05"))
        compare(Number(stub.requests[0].toTime), page.endOfDay("2024-01-09"))
    }

    function test_requestRefreshSelectedScopeRequiresSelection() {
        stub.requests = []
        page.scope = 1
        page.selection = []
        page.requestRefresh()
        compare(stub.requests.length, 0)
        page.selection = ["wxid_alice", "team@chatroom"]
        page.requestRefresh()
        compare(stub.requests.length, 1)
        compare(stub.requests[0].scope, 1)
        compare(stub.requests[0].talkers.length, 2)
    }

    function test_bodyAreaEndsWithScroller() {
        var body = byName(page, "analyticsBody")
        verify(body !== null)
        var last = body.children[body.children.length - 1]
        compare(last.objectName, "analyticsScroller")
        var scroller = byName(page, "analyticsScroller")
        verify(scroller !== null)
        compare(scroller.parent.objectName, "analyticsBody")
    }

    function test_controlsNoLongerHostInlinePanels() {
        var controls = byName(page, "analyticsControls")
        verify(controls !== null)
        compare(byName(page, "customRangePanel"), null)
        compare(byName(page, "pickerPanel"), null)
    }

    function test_pickerPopupOpensClosesAndKeepsSelection() {
        stub.requests = []
        page.scope = 1
        page.selection = []
        page.openPicker(null)
        wait(0)
        compare(page.pickerOpen, true)
        compare(byName(page, "pickerDoneButton"), null)
        page.toggleSelection("wxid_alice")
        compare(page.draftSelection.length, 1)
        compare(page.selection.length, 0)
        compare(stub.requests.length, 0)
        page.closePicker(true)
        wait(0)
        compare(page.pickerOpen, false)
        compare(page.selection.length, 1)
        compare(stub.requests.length, 1)
        compare(stub.requests[0].talkers.length, 1)
        page.openPicker(null)
        wait(0)
        compare(page.pickerOpen, true)
        page.toggleSelection("team@chatroom")
        compare(page.draftSelection.length, 2)
        compare(page.selection.length, 1)
        compare(stub.requests.length, 1)
        page.closePicker(true)
        wait(0)
        compare(page.pickerOpen, false)
        compare(page.selection.length, 2)
        compare(stub.requests.length, 2)
        compare(stub.requests[1].talkers.length, 2)
    }

    function test_pickerOutsideClickAppliesSelection() {
        stub.requests = []
        page.scope = 1
        page.selection = []
        page.openPicker(null)
        wait(0)
        page.toggleSelection("wxid_alice")
        compare(page.selection.length, 0)
        compare(stub.requests.length, 0)
        mouseClick(page, page.width - 10, page.height - 10)
        wait(0)
        compare(page.pickerOpen, false)
        compare(stub.requests.length, 1)
        compare(stub.requests[0].talkers.length, 1)
    }

    function test_pickerKeepsQuerySelectionWhenReopened() {
        stub.requests = []
        page.scope = 2
        page.openPicker(null)
        wait(0)
        var filter = findChild(page, "pickerFilter")
        verify(filter !== null)
        verify(findChild(page, "pickerSelectAll") !== null)
        verify(findChild(page, "pickerInvertButton") !== null)
        verify(findChild(page, "pickerClearButton") !== null)
        filter.text = "ali"
        wait(0)
        compare(page.pickerQuery, "ali")
        compare(page.pickerVisibleCount, 1)
        compare(page.pickerAllChecked, false)
        page.togglePickerSelectAll()
        compare(page.draftSelection.length, 1)
        compare(page.draftSelection[0], "wxid_alice")
        compare(page.pickerAllChecked, true)
        page.closePicker(true)
        wait(0)
        compare(page.selection.length, 1)

        page.openPicker(null)
        wait(0)
        compare(page.pickerQuery, "ali")
        filter = findChild(page, "pickerFilter")
        verify(filter !== null)
        compare(filter.text, "ali")
        compare(page.draftSelection.length, 1)
        compare(page.draftSelection[0], "wxid_alice")
        page.closePicker(false)
        wait(0)
    }

    function test_pickerSelectAllInvertAndClear() {
        stub.requests = []
        page.scope = 2
        page.openPicker(null)
        wait(0)
        compare(page.pickerVisibleCount, 2)
        page.togglePickerSelectAll()
        compare(page.draftSelection.length, 2)
        verify(page.draftSelection.indexOf("team@chatroom") >= 0)
        verify(page.draftSelection.indexOf("wxid_alice") >= 0)
        verify(page.draftSelection.indexOf("gh_hidden") < 0)
        compare(page.pickerAllChecked, true)
        page.togglePickerSelectAll()
        compare(page.draftSelection.length, 0)
        compare(page.pickerAllChecked, false)

        page.toggleSelection("team@chatroom")
        page.invertPickerSelection()
        compare(page.draftSelection.length, 1)
        compare(page.draftSelection[0], "wxid_alice")
        page.clearPickerSelection()
        compare(page.draftSelection.length, 0)

        page.draftSelection = ["team@chatroom"]
        page.pickerQuery = "ali"
        wait(0)
        compare(page.pickerVisibleCount, 1)
        page.togglePickerSelectAll()
        compare(page.draftSelection.length, 2)
        verify(page.draftSelection.indexOf("team@chatroom") >= 0)
        verify(page.draftSelection.indexOf("wxid_alice") >= 0)
        page.invertPickerSelection()
        compare(page.draftSelection.length, 1)
        compare(page.draftSelection[0], "team@chatroom")
        page.clearPickerSelection()
        compare(page.draftSelection.length, 0)
        page.closePicker(false)
        wait(0)
    }

    function test_pickerAndTopConversationsShowAvatars() {
        stub.analyticsReport = reportWithDays()
        page.scope = 2
        wait(0)
        var topAvatar = byName(page, "topConversationAvatar")
        verify(topAvatar !== null)
        compare(topAvatar.userName, "wxid_alice")
        compare(topAvatar.view, stub)
        page.pickerQuery = "team"
        page.openPicker(null)
        wait(0)
        var pickerList = findChild(page, "pickerList")
        verify(pickerList !== null)
        compare(pickerList.count, 1)
        var pickerRow = pickerList.itemAtIndex(0)
        verify(pickerRow !== null)
        var pickerAvatar = findChild(pickerRow, "pickerAvatar")
        verify(pickerAvatar !== null)
        compare(pickerAvatar.userName, "team@chatroom")
        compare(pickerAvatar.view, stub)
        verify(stub.requestedAvatars.indexOf("team@chatroom") >= 0)
        verify(stub.requestedAvatars.indexOf("wxid_alice") >= 0)
        page.closePicker(false)
        wait(0)
    }

    function test_scopeSwitchOpensAndClosesPicker() {
        stub.requests = []
        page.scope = 2
        page.selection = ["wxid_alice"]
        page.selectScope(1, null)
        wait(0)
        compare(page.scope, 2)
        compare(page.pickerOpen, true)
        compare(stub.requests.length, 0)
        page.closePicker(true)
        wait(0)
        compare(page.pickerOpen, false)
        compare(page.scope, 1)
        compare(stub.requests.length, 1)
        compare(stub.requests[0].scope, 1)
        page.selectScope(2, null)
        wait(0)
        compare(page.scope, 2)
        compare(page.pickerOpen, false)
        compare(stub.requests.length, 2)
        compare(stub.requests[1].scope, 2)
    }

    function test_pickerDraftDoesNotHideDisplayedReport() {
        stub.analyticsReport = reportWithDays()
        page.scope = 1
        page.selection = ["wxid_alice"]
        wait(0)
        compare(page.reportHasData, true)
        compare(page.emptyStateVisible, false)
        page.openPicker(null)
        wait(0)
        page.toggleSelection("wxid_alice")
        compare(page.draftSelection.length, 0)
        compare(page.selection.length, 1)
        compare(page.selectionReady, true)
        compare(page.reportHasData, true)
        compare(page.emptyStateVisible, false)
        compare(byName(page, "analyticsScroller").visible, true)
        page.closePicker(true)
        wait(0)
        compare(page.selection.length, 0)
        compare(page.selectionReady, false)
        compare(page.emptyStateVisible, true)
        compare(stub.requests.length, 0)
    }

    function test_busyShowsGlobalLoadingOverlay() {
        var overlay = byName(page, "analyticsLoadingOverlay")
        verify(overlay !== null)
        compare(overlay.visible, false)
        stub.analyticsBusy = true
        wait(0)
        compare(overlay.visible, true)
        compare(overlay.width, page.width)
        compare(overlay.height, page.height)
        var indicator = byName(page, "analyticsLoadingIndicator")
        verify(indicator !== null)
        compare(indicator.running, true)
        stub.analyticsBusy = false
        wait(0)
        compare(overlay.visible, false)
    }

    function test_monthCellsBuildsFortyTwoCellGrid() {
        var leap = page.monthCells(2024, 2)
        compare(leap.length, 42)
        compare(leap[0].day, 0)
        compare(leap[4].day, 1)
        compare(leap[4].date, "2024-02-01")
        compare(leap[32].date, "2024-02-29")
        var normal = page.monthCells(2023, 2)
        compare(normal.length, 42)
        var has29 = false
        for (var i = 0; i < normal.length; ++i) {
            if (normal[i].date === "2023-02-29")
                has29 = true
        }
        compare(has29, false)
    }

    function test_customDatePickerDefaultsAndApplies() {
        stub.requests = []
        page.customFrom = ""
        page.customTo = ""
        page.rangeDays = 0
        page.openCustomRange("from", null)
        wait(0)
        compare(page.customOpen, true)
        compare(page.draftTo, page.todayString())
        compare(page.draftFrom, page.shiftDayString(page.todayString(), -30))
        page.pickCustomDate("2024-01-05")
        compare(page.draftFrom, "2024-01-05")
        compare(page.pickTarget, "to")
        page.pickCustomDate("2024-01-09")
        compare(page.draftTo, "2024-01-09")
        compare(page.isDraftDay("2024-01-05"), true)
        compare(page.isDraftInRange("2024-01-07"), true)
        page.applyCustomRange(page.draftFrom, page.draftTo)
        wait(0)
        compare(page.customOpen, false)
        compare(page.customFrom, "2024-01-05")
        compare(page.customTo, "2024-01-09")
        compare(page.rangeDays, -1)
        compare(stub.requests.length, 1)
        compare(Number(stub.requests[0].fromTime), page.parseDay("2024-01-05"))
        compare(Number(stub.requests[0].toTime), page.endOfDay("2024-01-09"))
    }

    function test_customRangeChipOpensDatePicker() {
        var chip = byName(page, "customRangeChip")
        verify(chip !== null)
        page.rangeDays = 0
        mouseClick(chip)
        wait(0)
        compare(page.customOpen, true)
        page.closeCustomRange()
        wait(0)
        compare(page.customOpen, false)
    }

    function test_customDatePickerClampsReverseRangeAndCancelKeepsApplied() {
        page.customFrom = "2024-02-10"
        page.customTo = "2024-02-20"
        page.openCustomRange("from", null)
        wait(0)
        page.pickCustomDate("2024-02-25")
        compare(page.draftFrom, "2024-02-25")
        compare(page.draftTo, "2024-02-25")
        compare(page.pickTarget, "to")
        page.pickCustomDate("2024-02-10")
        compare(page.draftFrom, "2024-02-10")
        compare(page.draftTo, "2024-02-10")
        page.closeCustomRange()
        wait(0)
        compare(page.customOpen, false)
        compare(page.customFrom, "2024-02-10")
        compare(page.customTo, "2024-02-20")
        compare(page.rangeDays, 0)
    }

    function test_selectionReadyHidesStaleReportWhenScopeSelected() {
        stub.analyticsReport = reportWithDays()
        page.scope = 1
        page.selection = []
        wait(0)
        compare(page.hasReport, true)
        compare(page.selectionReady, false)
        compare(page.reportHasData, false)
        compare(page.emptyStateVisible, true)
        compare(byName(page, "analyticsScroller").visible, false)
        page.selection = ["wxid_alice"]
        compare(page.selectionReady, true)
        compare(page.reportHasData, true)
        compare(page.emptyStateVisible, false)
    }
    function test_hoverStateDefaultsAndReset() {
        var content = byName(page, "analyticsReportContent")
        verify(content !== null)
        compare(content.dailyHoverIndex, -1)
        compare(content.hourHoverIndex, -1)
        content.dailyHoverIndex = 2
        content.hourHoverIndex = 9
        compare(content.dailyHoverIndex, 2)
        compare(content.hourHoverIndex, 9)
        content.dailyHoverIndex = -1
        content.hourHoverIndex = -1
    }

    function test_reportDrivesCards() {
        stub.analyticsReport = reportWithDays()
        wait(0)
        compare(page.hasReport, true)
        compare(page.keywordItems.length, 2)
        compare(page.hourItems.length, 24)
        compare(page.dailySeries.length, 4)
        compare(byName(page, "emptyCard") !== null, true)
        compare(byName(page, "dailyCard") !== null, true)
        compare(byName(page, "hourlyCard") !== null, true)
        compare(byName(page, "typesCard") !== null, true)
        compare(byName(page, "keywordsCard") !== null, true)
        compare(byName(page, "topCard") !== null, true)
        compare(byName(page, "wordCloud") !== null, true)
        var dailyShape = byName(page, "dailyActivityShape")
        verify(dailyShape !== null)
        compare(dailyShape.visible, true)
        verify(dailyShape.width > 0)
        verify(dailyShape.height > 0)
        var hourBars = byName(page, "hourBars")
        verify(hourBars !== null)
        compare(hourBars.count, 24)
        compare(page.report.keywordsTruncated, false)
    }

    function emojiReport() {
        var report = reportWithDays()
        report.emojis = [
            { label: "[旺柴]", count: 33, emojiId: "wechat.classic.001",
              emojiAsset: "qrc:/emoji/wechat/classic/001.png" },
            { label: "[微笑]", count: 7, emojiId: "wechat.classic.002",
              emojiAsset: "qrc:/emoji/wechat/classic/002.png" }
        ]
        return report
    }

    function test_emojiCardRendersCatalogEmoji() {
        stub.analyticsReport = emojiReport()
        wait(50)
        compare(page.emojiItems.length, 2)
        var card = byName(page, "emojisCard")
        verify(card !== null)
        compare(card.visible, true)
        var label = byName(page, "emojiLabel")
        verify(label !== null)
        compare(label.effectiveSegments.length, 1)
        compare(label.effectiveSegments[0].kind, "emoji")
        compare(label.effectiveSegments[0].asset, "qrc:/emoji/wechat/classic/001.png")
        verify(label.text.indexOf('<img src="qrc:/emoji/wechat/classic/001.png" width="17" height="17"') >= 0)
        verify(label.implicitWidth >= 17)
        var chip = byName(page, "emojiChip")
        verify(chip !== null)
        compare(chip.width, label.implicitWidth + 18)
        var trigger = byName(page, "emojiTooltipTrigger")
        verify(trigger !== null)
        compare(trigger.hoverEnabled, true)
        compare(trigger.tooltipText, "旺柴, 33 times")
        var content = byName(page, "analyticsReportContent")
        verify(content !== null)
        compare(content.emojiTooltip(page.emojiItems[1]), "微笑, 7 times")
        var keyword = byName(page, "keywordLabel")
        verify(keyword !== null)
        compare(keyword.textFormat, Text.PlainText)
        compare(keyword.text.indexOf("<img"), -1)
        compare(keyword.text, "hello")
        compare(byName(page, "keywordsCard").visible, true)
        compare(byName(page, "wordCloud").visible, true)
    }

    function test_emojiCardHiddenWhenUnavailable() {
        var report = emojiReport()
        report.emojisAvailable = false
        stub.analyticsReport = report
        wait(50)
        var card = byName(page, "emojisCard")
        verify(card !== null)
        compare(card.visible, false)
        var warning = byName(page, "emojisUnavailableWarning")
        verify(warning !== null)
        compare(warning.visible, true)
    }

    function test_emojiCardHiddenWhenOptedOut() {
        page.includeEmojis = false
        stub.analyticsReport = emojiReport()
        wait(50)
        compare(byName(page, "emojisCard").visible, false)
        compare(byName(page, "emojisUnavailableWarning").visible, false)
    }

    function test_emojiCardShowsPartialScanNotice() {
        var report = emojiReport()
        report.emojisTruncated = true
        stub.analyticsReport = report
        wait(50)
        var notice = byName(page, "emojisPartialNotice")
        verify(notice !== null)
        compare(notice.visible, true)
    }

    function test_emptyEmojiReportShowsNoCardOrWarning() {
        stub.analyticsReport = reportWithDays()
        wait(50)
        compare(byName(page, "emojisCard").visible, false)
        compare(byName(page, "emojisUnavailableWarning").visible, false)
    }

    function test_emptyReportShowsEmptyState() {
        stub.analyticsReport = ({
            talker: "wxid_alice",
            total: 0,
            activeDays: 0,
            hours: [],
            days: [],
            types: [],
            keywords: [],
            keywordsAvailable: false,
            keywordsTruncated: false,
            emojis: [],
            emojisAvailable: false,
            emojisTruncated: false,
            topConversations: []
        })
        wait(0)
        compare(page.hasReport, true)
        compare(page.reportHasData, false)
        compare(page.emptyStateVisible, true)
        var empty = byName(page, "emptyCard")
        verify(empty !== null)
        compare(empty.visible, true)
        var scroller = byName(page, "analyticsScroller")
        verify(scroller !== null)
        compare(scroller.visible, false)
    }

    function test_currentTalkerChangesDoNotRefreshAnalytics() {
        stub.analyticsReport = reportWithDays()
        page.scope = 2
        page.visible = true
        wait(0)
        stub.requests = []
        stub.currentTalker = "team@chatroom"
        wait(0)
        compare(stub.requests.length, 0)
    }

    function test_visibleWithNoReportWaitsForStartButton() {
        stub.analyticsReport = ({})
        page.analysisStarted = false
        page.scope = 2
        page.rangeDays = 0
        page.visible = false
        wait(0)
        stub.requests = []
        page.visible = true
        wait(0)
        compare(stub.requests.length, 0)
        compare(page.emptyStateVisible, true)
        var startButton = byName(page, "startAnalysisButton")
        verify(startButton !== null)
        compare(startButton.visible, true)
        mouseClick(startButton)
        wait(0)
        compare(stub.requests.length, 1)
        compare(stub.requests[0].scope, 2)
        compare(stub.requests[0].hasOwnProperty("talkers"), false)
    }

    function test_firstAnalysisWaitsForStartThenOptionsAutoRefresh() {
        stub.analyticsReport = ({})
        page.analysisStarted = false
        page.scope = 2
        page.rangeDays = 0
        page.visible = true
        wait(0)
        stub.requests = []

        page.selectPresetRange(30)
        wait(0)
        compare(page.rangeDays, 30)
        compare(stub.requests.length, 0)

        page.applyCustomRange("2024-01-05", "2024-01-09")
        wait(0)
        compare(page.rangeDays, -1)
        compare(stub.requests.length, 0)

        page.scope = 1
        page.selection = ["wxid_alice"]
        page.openPicker(null)
        wait(0)
        page.toggleSelection("team@chatroom")
        page.closePicker(true)
        wait(0)
        compare(page.selection.length, 2)
        compare(stub.requests.length, 0)

        var startButton = byName(page, "startAnalysisButton")
        verify(startButton !== null)
        compare(startButton.visible, true)
        mouseClick(startButton)
        wait(0)
        compare(stub.requests.length, 1)
        compare(stub.requests[0].scope, 1)
        compare(stub.requests[0].talkers.length, 2)
        compare(Number(stub.requests[0].fromTime), page.parseDay("2024-01-05"))
        compare(Number(stub.requests[0].toTime), page.endOfDay("2024-01-09"))

        page.selectPresetRange(90)
        wait(0)
        compare(stub.requests.length, 2)
        compare(stub.requests[1].scope, 1)
        compare(stub.requests[1].talkers.length, 2)
        compare(stub.requests[1].hasOwnProperty("toTime"), false)

        page.selectScope(2, null)
        wait(0)
        compare(stub.requests.length, 3)
        compare(stub.requests[2].scope, 2)
    }

    function test_visibleWithExistingReportDoesNotAutoRefresh() {
        stub.analyticsReport = reportWithDays()
        page.scope = 2
        page.visible = true
        wait(0)
        stub.requests = []
        page.visible = false
        wait(0)
        page.visible = true
        wait(0)
        compare(stub.requests.length, 0)
    }

    function test_shareButtonRequiresReportData() {
        var button = byName(page, "shareButton")
        verify(button !== null)
        compare(button.enabled, false)
        page.openSharePreview()
        compare(page.shareDialogOpen, false)
        compare(exporterStub.captureCount, 0)

        stub.analyticsReport = reportWithDays()
        wait(0)
        compare(button.enabled, true)
    }

    function test_sharePreviewCapturesAndSupportsViewerActions() {
        stub.analyticsReport = reportWithDays()
        page.scope = 2
        page.rangeDays = 30
        page.windowMargin = 24
        page.shellRadius = 8
        wait(0)
        var button = byName(page, "shareButton")
        verify(button !== null)
        mouseClick(button)
        tryCompare(exporterStub, "captureCount", 1)
        wait(0)

        compare(page.shareDialogOpen, true)
        compare(exporterStub.captureCount, 1)
        compare(exporterStub.captureWidth, 960)
        verify(exporterStub.captureHeight > exporterStub.captureWidth)
        verify(exporterStub.captureItem !== null)
        compare(exporterStub.captureItem.objectName, "analyticsReportSurface")
        compare(byName(page, "shareCaptureHost"), null)
        var dialog = byName(page, "shareDialog")
        verify(dialog !== null)
        compare(dialog.opened, true)
        compare(dialog.maximized, false)
        compare(dialog.x, 24)
        compare(dialog.y, 24)
        compare(dialog.width, dialog.parent.width - 48)
        compare(dialog.height, dialog.parent.height - 48)
        var dialogContent = dialog.contentItem
        verify(dialogContent !== null)
        var dialogScrim = byName(dialogContent, "shareDialogScrim")
        verify(dialogScrim !== null)
        compare(dialogScrim.width, dialog.width)
        compare(dialogScrim.height, dialog.height)
        compare(dialogScrim.radius, 8)
        var panel = byName(dialogContent, "shareDialogPanel")
        verify(panel !== null)
        var viewer = byName(dialogContent, "imageViewer")
        verify(viewer !== null)
        tryCompare(viewer, "imageReady", true)
        wait(0)
        compare(page.shareHasImage, true)

        var flick = byName(dialogContent, "viewerFlick")
        var viewerImage = byName(dialogContent, "viewerImage")
        verify(flick !== null)
        verify(viewerImage !== null)
        verify(viewerImage.width <= flick.width)
        verify(viewerImage.height <= flick.height)
        var initialScale = viewer.scale
        verify(initialScale > 0)
        compare(byName(dialogContent, "viewerFitWidth"), null)
        compare(byName(dialogContent, "viewerActualSize"), null)
        var zoomInButton = byName(dialogContent, "viewerZoomIn")
        var zoomOutButton = byName(dialogContent, "viewerZoomOut")
        verify(zoomInButton !== null)
        verify(zoomOutButton !== null)
        mouseClick(zoomInButton)
        wait(0)
        verify(viewer.scale > initialScale)
        mouseClick(zoomOutButton)
        wait(0)
        verify(Math.abs(viewer.scale - initialScale) < 0.001)
        var wheelScale = viewer.scale
        mouseWheel(flick, flick.width / 2, flick.height / 2, 0, 120, Qt.NoButton, Qt.NoModifier, 0)
        wait(0)
        verify(viewer.scale > wheelScale)

        var maximizeButton = byName(dialogContent, "viewerMaximizeButton")
        verify(maximizeButton !== null)
        mouseClick(maximizeButton)
        wait(0)
        compare(dialog.maximized, true)
        compare(panel.width, dialog.width)
        compare(panel.height, dialog.height)
        mouseClick(maximizeButton)
        wait(0)
        compare(dialog.maximized, false)

        var copyButton = byName(dialogContent, "shareCopyButton")
        verify(copyButton !== null)
        compare(copyButton.enabled, true)
        mouseClick(copyButton)
        wait(0)
        compare(exporterStub.copyCount, 1)
        verify(page.shareMessage.length > 0)
        compare(page.shareMessageIsError, false)

        page.saveShareImage("file:///tmp/analytics.png")
        verify(exporterStub.savedUrl.length > 0)
        compare(page.shareMessageIsError, false)

        dialog.close()
        wait(0)
        compare(page.shareDialogOpen, false)
        compare(exporterStub.hasImage, false)
    }

    function test_shareCaptureAndOutputFailuresAreReported() {
        stub.analyticsReport = reportWithDays()
        wait(0)
        exporterStub.captureSucceeds = false
        page.openSharePreview()
        tryCompare(exporterStub, "captureCount", 1)
        wait(0)
        compare(page.shareDialogOpen, true)
        compare(page.shareHasImage, false)
        verify(page.shareErrorText.length > 0)
        var dialog = byName(page, "shareDialog")
        verify(dialog !== null)
        var copyButton = byName(dialog.contentItem, "shareCopyButton")
        verify(copyButton !== null)
        compare(copyButton.enabled, false)

        exporterStub.captureSucceeds = true
        page.openSharePreview()
        tryCompare(exporterStub, "captureCount", 2)
        wait(0)
        exporterStub.copySucceeds = false
        page.copyShareImage()
        compare(page.shareMessageIsError, true)
        verify(page.shareMessage.length > 0)
        exporterStub.saveSucceeds = false
        page.saveShareImage("file:///tmp/analytics.png")
        compare(page.shareMessageIsError, true)
    }
}
