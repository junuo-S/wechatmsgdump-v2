import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Shapes

import "../js/analyticsformat.js" as AnalyticsFormat
import "../js/emoji.js" as EmojiHtml
import "../theme"

ColumnLayout {
    id: reportContent
    objectName: "analyticsReportContent"
    property var report: ({})
    property bool hasReport: false
    property bool includeKeywords: false
    property bool includeEmojis: false
    property var view: null
    property var dailySeries: []
    property var hourItems: []
    property var keywordItems: []
    property var emojiItems: []
    property int dailyHoverIndex: -1
    property int hourHoverIndex: -1
    property bool wordCloudPainted: false
    signal conversationRequested(string talker)
    spacing: 14

    function formatCount(value) {
        return AnalyticsFormat.formatCount(value)
    }

    function emojiTooltip(emoji) {
        if (!emoji)
            return ""
        return qsTr("%1, %2 times").arg(EmojiHtml.displayName(emoji.label), reportContent.formatCount(emoji.count))
    }

    function completenessWarning() {
        const report = reportContent.report
        if (!reportContent.hasReport || !report)
            return ""
        if (report.partial === true) {
            const failed = Number(report.failedTables) || 1
            return qsTr("%n message table(s) could not be fully read. The report is incomplete.", "", failed)
        }
        const skipped = Number(report.skippedTables) || 0
        if (skipped > 0)
            return qsTr("%n conversation(s) had no readable message table and were skipped.", "", skipped)
        return ""
    }

    function formatDay(value) {
        return AnalyticsFormat.formatDay(value)
    }

    function axisDayLabel(value, longSpan) {
        return AnalyticsFormat.axisDayLabel(value, longSpan)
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

    function maxValue(values) {
        return AnalyticsFormat.maxValue(values)
    }

    function seriesIndexAt(x, width, count) {
        return AnalyticsFormat.seriesIndexAt(x, width, count)
    }

    function requestWordCloudRepaint() {
        reportContent.wordCloudPainted = false
        cloudCanvas.requestPaint()
    }

    GridLayout {
        Layout.fillWidth: true
        columns: 3
        columnSpacing: 12
        rowSpacing: 12

        Repeater {
            model: [
                { title: qsTr("Messages"), value: reportContent.formatCount(reportContent.report.total) },
                { title: qsTr("Active days"), value: reportContent.formatCount(reportContent.report.activeDays) },
                { title: qsTr("Conversations"), value: reportContent.formatCount(reportContent.report.conversations) },
                { title: qsTr("Sent"), value: reportContent.hasReport && reportContent.report.sentAvailable ? reportContent.formatCount(reportContent.report.sent) : "—" },
                { title: qsTr("Received"), value: reportContent.hasReport && reportContent.report.sentAvailable ? reportContent.formatCount(reportContent.report.received) : "—" },
                { title: qsTr("Busiest day"), value: reportContent.formatCount(reportContent.report.maxDayCount) }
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
        visible: reportContent.hasReport && reportContent.report.sentAvailable === false
        text: qsTr("The sent and received split needs a sender map that only databases merged by this version contain. Merge the database again from the decrypt page to see it.")
        color: Theme.textSecondary
        font.pixelSize: Theme.fontSmall
        wrapMode: Text.WordWrap
    }

    Text {
        Layout.fillWidth: true
        visible: reportContent.completenessWarning().length > 0
        text: reportContent.completenessWarning()
        color: Theme.textSecondary
        font.pixelSize: Theme.fontSmall
        wrapMode: Text.WordWrap
    }

    Text {
        Layout.fillWidth: true
        visible: reportContent.hasReport && reportContent.includeKeywords && reportContent.report.keywordsAvailable !== true
        text: qsTr("Keyword statistics could not be read for this report.")
        color: Theme.textSecondary
        font.pixelSize: Theme.fontSmall
        wrapMode: Text.WordWrap
    }

    Text {
        objectName: "emojisUnavailableWarning"
        Layout.fillWidth: true
        visible: reportContent.hasReport && reportContent.includeEmojis && reportContent.report.emojisAvailable !== true
        text: qsTr("Emoji statistics could not be read for this report.")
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
        visible: reportContent.dailySeries.length > 0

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
                    text: qsTr("peak %1 / day").arg(reportContent.formatCount(reportContent.hasReport ? reportContent.report.maxDayCount : 0))
                    color: Theme.textSecondary
                    font.pixelSize: Theme.fontSmall
                }
            }

            Item {
                id: dailyPlot
                Layout.fillWidth: true
                Layout.fillHeight: true
                property real axisHeight: 18
                property var series: reportContent.dailySeries
                readonly property real plotHeight: Math.max(1, height - axisHeight)

                function peakValue() {
                    var values = series.map(function(item) { return Number(item.count) || 0 })
                    return reportContent.maxValue(values)
                }

                function pointX(index) {
                    var slot = width / Math.max(1, series.length)
                    return (index + 0.5) * slot
                }

                function pointY(index) {
                    var item = series[index]
                    if (item === undefined)
                        return plotHeight
                    return plotHeight - ((Number(item.count) || 0) / peakValue()) * Math.max(1, plotHeight - 16)
                }

                function areaPoints() {
                    var points = []
                    if (series.length === 0 || width <= 0 || height <= 0)
                        return points
                    points.push(Qt.point(0, plotHeight))
                    for (var i = 0; i < series.length; ++i)
                        points.push(Qt.point(pointX(i), pointY(i)))
                    points.push(Qt.point(width, plotHeight))
                    points.push(Qt.point(0, plotHeight))
                    return points
                }

                function linePoints() {
                    var points = []
                    if (series.length === 0 || width <= 0 || height <= 0)
                        return points
                    for (var i = 0; i < series.length; ++i)
                        points.push(Qt.point(pointX(i), pointY(i)))
                    return points
                }

                function tickItems() {
                    var result = []
                    if (series.length === 0 || width <= 0 || height <= 0)
                        return result
                    var tickCount = Math.max(2, Math.min(6, Math.floor(width / 96)))
                    var seen = {}
                    for (var t = 0; t < tickCount; ++t) {
                        var index = Math.round(t * (series.length - 1) / (tickCount - 1))
                        if (seen[index] === true)
                            continue
                        seen[index] = true
                        var longSpan = reportContent.hasReport && Number(reportContent.report.activeDays) > 400
                        result.push({
                            label: reportContent.axisDayLabel(series[index].day, longSpan),
                            x: pointX(index),
                            align: t === 0 ? 0 : (t === tickCount - 1 ? 2 : 1)
                        })
                    }
                    return result
                }

                Shape {
                    id: dailyShape
                    objectName: "dailyActivityShape"
                    anchors.fill: parent
                    antialiasing: true
                    visible: dailyPlot.series.length > 0

                    ShapePath {
                        fillColor: "#1A07C160"
                        strokeColor: "transparent"
                        strokeWidth: 0
                        PathPolyline {
                            path: dailyPlot.areaPoints()
                        }
                    }

                    ShapePath {
                        fillColor: "transparent"
                        strokeColor: Theme.accent
                        strokeWidth: 1.6
                        capStyle: ShapePath.RoundCap
                        joinStyle: ShapePath.RoundJoin
                        PathPolyline {
                            path: dailyPlot.linePoints()
                        }
                    }
                }

                Rectangle {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    y: dailyPlot.plotHeight - 0.5
                    height: 1
                    color: Theme.hairline
                    visible: dailyPlot.series.length > 0
                }

                Repeater {
                    model: dailyPlot.tickItems()

                    Text {
                        required property var modelData
                        x: modelData.align === 0 ? 2 : (modelData.align === 2 ? dailyPlot.width - width - 2 : modelData.x - width / 2)
                        y: dailyPlot.height - 14
                        text: modelData.label
                        color: Theme.textTertiary
                        font.pixelSize: 10
                    }
                }

                ClickArea {
                    anchors.fill: parent
                    hoverEnabled: true
                    acceptedButtons: Qt.NoButton
                    keyboardFocusable: false
                    accessibleRole: Accessible.NoRole
                    onPositionChanged: reportContent.dailyHoverIndex = reportContent.seriesIndexAt(mouse.x, width, dailyPlot.series.length)
                    onExited: reportContent.dailyHoverIndex = -1
                }

                Rectangle {
                    x: dailyPlot.pointX(reportContent.dailyHoverIndex) - 0.5
                    y: 0
                    width: 1
                    height: dailyPlot.plotHeight
                    color: "#6607C160"
                    visible: reportContent.dailyHoverIndex >= 0 && reportContent.dailyHoverIndex < dailyPlot.series.length
                }

                Rectangle {
                    x: dailyPlot.pointX(reportContent.dailyHoverIndex) - 3.5
                    y: dailyPlot.pointY(reportContent.dailyHoverIndex) - 3.5
                    width: 7
                    height: 7
                    radius: 3.5
                    color: Theme.accent
                    visible: reportContent.dailyHoverIndex >= 0 && reportContent.dailyHoverIndex < dailyPlot.series.length
                }

                Rectangle {
                    id: dailyTip
                    readonly property var item: reportContent.dailyHoverIndex >= 0 && reportContent.dailyHoverIndex < dailyPlot.series.length ? dailyPlot.series[reportContent.dailyHoverIndex] : null
                    visible: dailyTip.item !== null && dailyPlot.series.length > 0
                    width: dailyTipColumn.implicitWidth + 16
                    height: dailyTipColumn.implicitHeight + 10
                    x: Math.max(2, Math.min(dailyPlot.width - width - 2, dailyPlot.pointX(reportContent.dailyHoverIndex) - width / 2))
                    y: Math.max(2, dailyPlot.pointY(reportContent.dailyHoverIndex) - height - 10)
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
                                var start = reportContent.formatDay(dailyTip.item.day)
                                var end = reportContent.formatDay(dailyTip.item.endDay)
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
                                var text = qsTr("%1 messages").arg(reportContent.formatCount(dailyTip.item.count))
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
        visible: reportContent.hourItems.length === 24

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
                    text: qsTr("peak %1:00").arg(reportContent.hasReport ? reportContent.report.peakHour : 0)
                    color: Theme.textSecondary
                    font.pixelSize: Theme.fontSmall
                }
            }

            Item {
                id: hourPlot
                Layout.fillWidth: true
                Layout.fillHeight: true
                property real axisHeight: 16
                property var series: reportContent.hourItems
                property int peakHour: reportContent.hasReport ? (Number(reportContent.report.peakHour) || 0) : -1
                readonly property real plotHeight: Math.max(1, height - axisHeight)

                function peakValue() {
                    var values = series.map(function(item) { return Number(item.count) || 0 })
                    return reportContent.maxValue(values)
                }

                function slotWidth() {
                    return width / 24
                }

                function barWidth() {
                    return Math.max(2, slotWidth() - 3)
                }

                function barHeight(index) {
                    var item = series[index]
                    if (item === undefined)
                        return 0
                    return ((Number(item.count) || 0) / peakValue()) * Math.max(1, plotHeight - 8)
                }

                function barX(index) {
                    return index * slotWidth() + (slotWidth() - barWidth()) / 2
                }

                function pointY(index) {
                    return plotHeight - barHeight(index)
                }

                Rectangle {
                    x: 0
                    y: hourPlot.plotHeight - 0.5
                    width: hourPlot.width
                    height: 1
                    color: Theme.hairline
                    visible: hourPlot.series.length === 24
                }

                Repeater {
                    objectName: "hourBars"
                    model: hourPlot.series.length === 24 ? hourPlot.series : []

                    Rectangle {
                        required property var modelData
                        required property int index
                        x: hourPlot.barX(index)
                        y: hourPlot.plotHeight - hourPlot.barHeight(index)
                        width: hourPlot.barWidth()
                        height: Math.max(1, hourPlot.barHeight(index))
                        color: index === reportContent.hourHoverIndex ? "#5907C160" : (index === hourPlot.peakHour ? Theme.accent : Theme.disabledBackground)
                    }
                }

                Repeater {
                    model: [0, 6, 12, 18, 23]

                    Text {
                        required property int modelData
                        x: modelData === 0 ? 2 : (modelData === 23 ? hourPlot.width - width - 2 : (modelData + 0.5) * hourPlot.slotWidth() - width / 2)
                        y: hourPlot.height - 14
                        text: modelData + ":00"
                        color: Theme.textTertiary
                        font.pixelSize: 10
                    }
                }

                ClickArea {
                    anchors.fill: parent
                    hoverEnabled: true
                    acceptedButtons: Qt.NoButton
                    keyboardFocusable: false
                    accessibleRole: Accessible.NoRole
                    onPositionChanged: reportContent.hourHoverIndex = reportContent.seriesIndexAt(mouse.x, width, 24)
                    onExited: reportContent.hourHoverIndex = -1
                }

                Rectangle {
                    id: hourTip
                    readonly property var item: reportContent.hourHoverIndex >= 0 && reportContent.hourHoverIndex < hourPlot.series.length ? hourPlot.series[reportContent.hourHoverIndex] : null
                    visible: hourTip.item !== null
                    width: hourTipColumn.implicitWidth + 16
                    height: hourTipColumn.implicitHeight + 10
                    x: Math.max(2, Math.min(hourPlot.width - width - 2, (reportContent.hourHoverIndex + 0.5) * hourPlot.slotWidth() - width / 2))
                    y: Math.max(2, hourPlot.pointY(reportContent.hourHoverIndex) - height - 10)
                    radius: 6
                    color: "#DD19191A"
                    z: 10

                    ColumnLayout {
                        id: hourTipColumn
                        anchors.centerIn: parent
                        spacing: 1

                        Text {
                            text: reportContent.hourHoverIndex < 0 ? "" : qsTr("%1:00 - %2:00").arg(reportContent.hourHoverIndex).arg((reportContent.hourHoverIndex + 1) % 24)
                            color: "#FFFFFF"
                            font.pixelSize: Theme.fontTiny
                            font.bold: true
                        }

                        Text {
                            text: hourTip.item === null ? "" : qsTr("%1 messages").arg(reportContent.formatCount(hourTip.item.count))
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
        visible: reportContent.hasReport && reportContent.report.types !== undefined && reportContent.report.types.length > 0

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
                model: reportContent.hasReport && reportContent.report.types !== undefined ? reportContent.report.types.slice(0, 8) : []

                RowLayout {
                    required property var modelData
                    Layout.fillWidth: true
                    spacing: 10

                    Text {
                        Layout.preferredWidth: 104
                        text: reportContent.typeName(modelData.type)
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
                            width: parent.width * (reportContent.report.total > 0 ? modelData.count / reportContent.report.total : 0)
                            height: parent.height
                            radius: parent.radius
                            color: Theme.accent
                        }
                    }

                    Text {
                        Layout.preferredWidth: 64
                        text: reportContent.formatCount(modelData.count)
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
        visible: reportContent.hasReport && reportContent.includeKeywords && reportContent.report.keywordsAvailable === true && reportContent.keywordItems.length > 0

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
                    visible: reportContent.hasReport && reportContent.report.keywordsTruncated === true
                    text: qsTr("partial scan")
                    color: Theme.textTertiary
                    font.pixelSize: Theme.fontTiny
                }
            }

            Flow {
                Layout.fillWidth: true
                spacing: 8

                Repeater {
                    model: reportContent.keywordItems.slice(0, 40)

                    Rectangle {
                        required property var modelData
                        height: 24
                        width: wordLabel.implicitWidth + 18
                        radius: 12
                        color: Theme.panelBackground

                        Text {
                            id: wordLabel
                            objectName: "keywordLabel"
                            anchors.centerIn: parent
                            text: modelData.word
                            textFormat: Text.PlainText
                            color: Theme.textRegular
                            font.pixelSize: Theme.fontSmall
                        }

                        ClickArea {
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            keyboardFocusable: false
                            accessibleRole: Accessible.NoRole
                            ToolTip.visible: containsMouse
                            ToolTip.text: qsTr("%1 occurrences").arg(reportContent.formatCount(modelData.count))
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
                property var keywordItems: reportContent.keywordItems
                onWidthChanged: {
                    reportContent.wordCloudPainted = false
                    requestPaint()
                }
                onHeightChanged: {
                    reportContent.wordCloudPainted = false
                    requestPaint()
                }
                onKeywordItemsChanged: {
                    reportContent.wordCloudPainted = false
                    requestPaint()
                }
                onVisibleChanged: {
                    if (visible) {
                        reportContent.wordCloudPainted = false
                        requestPaint()
                    }
                }
                onPainted: reportContent.wordCloudPainted = true

                onPaint: {
                    var ctx = getContext("2d")
                    ctx.reset()
                    ctx.clearRect(0, 0, width, height)
                    var items = keywordItems
                    if (items.length === 0 || width <= 0 || height <= 0)
                        return
                    var palette = ["#07C160", "#16A34A", "#2FA36B", "#0E9F6E", "#4CAF50", "#5FB878", "#34A853", "#7DC4A0"]
                    var candidates = items.slice(0, 60)
                    var peak = reportContent.maxValue(candidates.map(function(item) { return item.count }))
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
        objectName: "emojisCard"
        Layout.fillWidth: true
        Layout.preferredHeight: emojiColumn.implicitHeight + 28
        radius: Theme.radiusCard
        color: Theme.cardBackground
        visible: reportContent.hasReport && reportContent.includeEmojis && reportContent.report.emojisAvailable === true && reportContent.emojiItems.length > 0

        ColumnLayout {
            id: emojiColumn
            anchors.fill: parent
            anchors.margins: 14
            spacing: 10

            RowLayout {
                Layout.fillWidth: true

                Text {
                    text: qsTr("High-frequency emojis")
                    color: Theme.textPrimary
                    font.pixelSize: Theme.fontBody
                    font.bold: true
                    Layout.fillWidth: true
                }

                Text {
                    objectName: "emojisPartialNotice"
                    visible: reportContent.hasReport && reportContent.report.emojisTruncated === true
                    text: qsTr("partial scan")
                    color: Theme.textTertiary
                    font.pixelSize: Theme.fontTiny
                }
            }

            Flow {
                Layout.fillWidth: true
                spacing: 8

                Repeater {
                    model: reportContent.emojiItems.slice(0, 40)

                    Rectangle {
                        required property var modelData
                        objectName: "emojiChip"
                        height: 26
                        width: emojiLabel.implicitWidth + 18
                        radius: 13
                        color: Theme.panelBackground

                        EmojiRichText {
                            id: emojiLabel
                            objectName: "emojiLabel"
                            anchors.centerIn: parent
                            segments: modelData && modelData.emojiAsset ? [EmojiHtml.emojiSegment(modelData)] : []
                            fallbackText: modelData && modelData.label !== undefined && modelData.label !== null ? String(modelData.label) : ""
                            emojiPixelSize: 17
                        }

                        ClickArea {
                            objectName: "emojiTooltipTrigger"
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            keyboardFocusable: false
                            accessibleRole: Accessible.NoRole
                            readonly property string tooltipText: reportContent.emojiTooltip(modelData)
                            ToolTip.visible: containsMouse
                            ToolTip.text: tooltipText
                        }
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
        visible: reportContent.hasReport && reportContent.report.topConversations !== undefined && reportContent.report.topConversations.length > 0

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
                model: reportContent.hasReport && reportContent.report.topConversations !== undefined ? reportContent.report.topConversations.slice(0, 10) : []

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
                            view: reportContent.view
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
                            text: reportContent.formatCount(modelData.count)
                            color: Theme.textSecondary
                            font.pixelSize: Theme.fontSmall
                            horizontalAlignment: Text.AlignRight
                        }
                    }

                    ClickArea {
                        id: rowArea
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        accessibleName: qsTr("%1, %2 messages").arg(modelData.name.length > 0 ? modelData.name : modelData.talker).arg(reportContent.formatCount(modelData.count))
                        accessibleDescription: qsTr("Open this conversation")
                        onClicked: reportContent.conversationRequested(modelData.talker)
                    }
                }
            }
        }
    }
}
