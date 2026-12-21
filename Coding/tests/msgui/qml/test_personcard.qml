import QtQuick
import QtTest
import "../../../msgui/resource/qml/components"
import "../../../msgui/resource/qml/theme"

// Presentation-level tests for the shared person card. The card owns no data:
// the page resolves view.personInfo() and passes a plain map in, so these tests
// feed exactly such maps and verify the rendered rows and the signals the page
// consumes. The database itself is covered by msgcore_tests.
TestCase {
    id: testCase
    name: "PersonCard"
    when: windowShown
    width: 640
    height: 480

    Component {
        id: cardComponent
        PersonCard {
            view: null
            categoryText: "Friend"
        }
    }

    Component {
        id: anchorComponent
        Rectangle {
            width: 40
            height: 40
            x: 24
            y: 24
        }
    }

    Component {
        id: spyComponent
        SignalSpy {}
    }

    function makeInfo(overrides) {
        var info = {
            userName: "wxid_alice",
            displayName: "Alice Zhang",
            nickName: "Alice",
            remark: "Alias remark",
            alias: "alice_id",
            category: 1,
            isSelf: false,
            known: true,
            hasChatHistory: true,
            hasConversation: true,
            messageCount: 12,
            timeText: "2026-12-14 12:00"
        }
        for (var key in overrides)
            info[key] = overrides[key]
        return info
    }

    function labelsOf(card) {
        var labels = []
        var rows = card.fieldRows
        for (var i = 0; i < rows.length; ++i)
            labels.push(rows[i].label)
        return labels
    }

    function test_fieldRows_describeKnownContact() {
        var card = createTemporaryObject(cardComponent, testCase)
        card.info = makeInfo({})
        compare(labelsOf(card), [qsTr("Nickname"), qsTr("Remark"), qsTr("WeChat ID"), qsTr("Type"), qsTr("Messages")])
        compare(card.fieldRows[0].value, "Alice")
        compare(card.fieldRows[4].value, qsTr("%1 messages · last %2").arg(12).arg("2026-12-14 12:00"))
    }

    function test_fieldRows_suppressEmptyAndDuplicateFields() {
        var card = createTemporaryObject(cardComponent, testCase)
        card.info = makeInfo({
            nickName: "Alice Zhang",
            remark: "",
            alias: ""
        })
        compare(labelsOf(card), [qsTr("Type"), qsTr("Messages")])
    }

    function test_fieldRows_degradeForUnknownAccount() {
        var card = createTemporaryObject(cardComponent, testCase)
        card.info = makeInfo({
            userName: "wxid_anon",
            displayName: "wxid_anon",
            nickName: "",
            remark: "",
            alias: "",
            known: false,
            hasChatHistory: false,
            hasConversation: false
        })
        // An account without a contact row has nothing to list; the card still
        // shows its id and the available actions.
        compare(labelsOf(card).length, 0)
    }

    function test_fieldRows_reportContactWithoutHistory() {
        var card = createTemporaryObject(cardComponent, testCase)
        card.info = makeInfo({
            known: true,
            hasChatHistory: false,
            hasConversation: false
        })
        compare(card.fieldRows[card.fieldRows.length - 1].label, qsTr("Messages"))
        compare(card.fieldRows[card.fieldRows.length - 1].value, qsTr("No chat history"))
    }

    function test_openFor_showsCardNearAnchor() {
        var card = createTemporaryObject(cardComponent, testCase)
        var anchor = createTemporaryObject(anchorComponent, testCase)
        card.openFor(makeInfo({}), anchor)
        tryCompare(card, "visible", true)
        wait(50)
        verify(card.x >= 8)
        verify(card.y >= 8)
    }

    function test_openConversationButtonEmitsTalker() {
        var card = createTemporaryObject(cardComponent, testCase)
        var spy = createTemporaryObject(spyComponent, testCase)
        spy.target = card
        spy.signalName = "openConversationRequested"
        card.openFor(makeInfo({}), null)
        tryCompare(card, "visible", true)

        var button = findChild(card.contentItem, "openConversationButton")
        verify(button !== null)
        button.clicked()

        compare(spy.count, 1)
        compare(spy.signalArguments[0][0], "wxid_alice")
        compare(card.visible, false)
    }

    function test_copyIdButtonEmitsAccount() {
        var card = createTemporaryObject(cardComponent, testCase)
        var spy = createTemporaryObject(spyComponent, testCase)
        spy.target = card
        spy.signalName = "copyAccountRequested"
        card.openFor(makeInfo({}), null)
        tryCompare(card, "visible", true)

        var button = findChild(card.contentItem, "copyIdButton")
        verify(button !== null)
        button.clicked()

        compare(spy.count, 1)
        compare(spy.signalArguments[0][0], "wxid_alice")
    }
}
