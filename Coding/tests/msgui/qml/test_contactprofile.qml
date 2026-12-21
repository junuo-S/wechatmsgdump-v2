import QtQuick
import QtTest
import "../../../msgui/resource/qml/components"
import "../../../msgui/resource/qml/theme"

// Presentation-level tests for the contact details pane. Like the person card,
// the pane is data-driven: the page passes the resolved person map and owns
// navigation, so these tests verify the rows, the "open conversation" gate and
// the signals the page connects to.
TestCase {
    id: testCase
    name: "ContactProfile"
    when: windowShown
    width: 640
    height: 480

    Component {
        id: profileComponent
        ContactProfile {
            width: 640
            height: 480
            categoryText: "Friend"
        }
    }

    Component {
        id: spyComponent
        SignalSpy {}
    }

    function makeInfo(overrides) {
        var info = {
            userName: "wxid_bob",
            displayName: "Bob Li",
            nickName: "Bob",
            remark: "Bob remark",
            alias: "bob_id",
            category: 1,
            isSelf: false,
            known: true,
            hasChatHistory: false,
            hasConversation: false,
            messageCount: 0,
            timeText: ""
        }
        for (var key in overrides)
            info[key] = overrides[key]
        return info
    }

    function test_fieldRows_alwaysReportMessages() {
        var profile = createTemporaryObject(profileComponent, testCase)
        profile.info = makeInfo({})
        var rows = profile.fieldRows
        compare(rows[rows.length - 1].label, qsTr("Messages"))
        compare(rows[rows.length - 1].value, qsTr("No chat history"))
    }

    function test_fieldRows_describeExistingConversation() {
        var profile = createTemporaryObject(profileComponent, testCase)
        profile.info = makeInfo({
            hasConversation: true,
            hasChatHistory: true,
            messageCount: 42,
            timeText: "2026-12-14 09:30"
        })
        var rows = profile.fieldRows
        compare(rows[rows.length - 1].value, qsTr("%1 messages · last %2").arg(42).arg("2026-12-14 09:30"))
    }

    function test_openButtonIsDisabledWithoutConversation() {
        var profile = createTemporaryObject(profileComponent, testCase)
        profile.info = makeInfo({})
        profile.visible = true

        var button = findChild(profile, "profileOpenButton")
        verify(button !== null)
        compare(button.enabled, false)
    }

    function test_openButtonEmitsTalker() {
        var profile = createTemporaryObject(profileComponent, testCase)
        var spy = createTemporaryObject(spyComponent, testCase)
        spy.target = profile
        spy.signalName = "openConversationRequested"
        profile.info = makeInfo({ hasConversation: true, hasChatHistory: true })
        profile.visible = true

        var button = findChild(profile, "profileOpenButton")
        verify(button !== null)
        compare(button.enabled, true)
        button.clicked()

        compare(spy.count, 1)
        compare(spy.signalArguments[0][0], "wxid_bob")
    }

    function test_copyButtonEmitsAccount() {
        var profile = createTemporaryObject(profileComponent, testCase)
        var spy = createTemporaryObject(spyComponent, testCase)
        spy.target = profile
        spy.signalName = "copyAccountRequested"
        profile.info = makeInfo({})
        profile.visible = true

        var button = findChild(profile, "profileCopyButton")
        verify(button !== null)
        button.clicked()

        compare(spy.count, 1)
        compare(spy.signalArguments[0][0], "wxid_bob")
    }

    function test_closeButtonEmitsCloseRequested() {
        var profile = createTemporaryObject(profileComponent, testCase)
        var spy = createTemporaryObject(spyComponent, testCase)
        spy.target = profile
        spy.signalName = "closeRequested"
        profile.info = makeInfo({})
        profile.visible = true

        var button = findChild(profile, "profileCloseButton")
        verify(button !== null)
        button.clicked()

        compare(spy.count, 1)
    }
}
