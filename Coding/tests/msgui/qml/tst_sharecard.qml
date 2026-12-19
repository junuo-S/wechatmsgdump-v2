import QtQuick
import QtTest
import "../../../msgui/qml/components"

TestCase {
    id: testCase
    name: "AnalyticsShareCard"
    when: windowShown
    visible: true
    width: 900
    height: 720

    QtObject {
        id: stub
        property int avatarRevision: 0
        property var requestedAvatars: []

        function requestAvatar(userName) {
            requestedAvatars = requestedAvatars.concat([userName])
        }
    }

    Component {
        id: cardComponent
        AnalyticsShareCard {}
    }

    function report() {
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

    function test_rendersHeaderAndReportContent() {
        var card = createTemporaryObject(cardComponent, testCase, {
            report: report(),
            hasReport: true,
            includeKeywords: true,
            view: stub,
            scopeText: "All conversations",
            rangeText: "All time",
            generatedAtText: "2026-01-01 12:00"
        })
        verify(card !== null)
        compare(card.width, 720)
        var title = byName(card, "shareCardTitle")
        verify(title !== null)
        compare(title.text, "Chat Analytics")
        var generated = byName(card, "shareCardGeneratedAt")
        verify(generated !== null)
        compare(generated.text, "Generated 2026-01-01 12:00")
        compare(byName(card, "analyticsReportContent") !== null, true)
        tryVerify(function() { return card.height > 200 }, 2000)
        verify(byName(card, "topConversationAvatar") !== null)
    }
}
