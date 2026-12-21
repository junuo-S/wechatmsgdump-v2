import QtQuick
import QtTest
import "../../../msgui/resource/qml/components"
import "../../../msgui/resource/qml/theme"

// Presentation-level regression tests for the conversation info drawer. The
// panel is data-driven through the view object, so a stub view keeps these
// tests independent of a database. The layout contract is that the info block
// stays packed against the top and only the flexible tail absorbs spare height.
TestCase {
    id: testCase
    name: "DetailsPanel"
    when: windowShown
    visible: true
    width: 640
    height: 480

    Component {
        id: viewComponent
        QtObject {
            property string currentTitle: "Alice Remark"
            property string currentTalker: "alice"
            property string versionLabel: "WeChat 4.x"
            property string databasePath: "D:/fixture/merged_db.db"
            property string selfName: "Owner"
            property int currentKind: 1
            property int avatarRevision: 0
            property var members: []
            function requestAvatar(userName) {
            }
        }
    }

    Component {
        id: panelComponent
        DetailsPanel {
            width: 288
            visible: true
            kindText: "Friends"
        }
    }

    function child(panel, name) {
        var item = findChild(panel, name)
        verify(item !== null, "missing details panel child: " + name)
        return item
    }

    function makePanel(view, height) {
        var panel = createTemporaryObject(panelComponent, testCase)
        panel.height = height
        panel.view = view
        wait(50)
        return panel
    }

    function verifyInfoBlockSpacing(panel) {
        var title = child(panel, "detailsTitle")
        var profile = child(panel, "detailsProfileRow")
        var idCard = child(panel, "detailsIdCard")
        var databaseCard = child(panel, "detailsDatabaseCard")
        var spacing = title.parent.spacing

        verify(spacing > 0)
        fuzzyCompare(profile.y, title.y + title.height + spacing, 0.5)
        fuzzyCompare(idCard.y, profile.y + profile.height + spacing, 0.5)
        fuzzyCompare(databaseCard.y, idCard.y + idCard.height + spacing, 0.5)
    }

    function test_singleConversation_keepsInfoBlockPackedAtTop() {
        var view = createTemporaryObject(viewComponent, testCase)
        var panel = makePanel(view, 900)
        var column = child(panel, "detailsColumn")
        var databaseCard = child(panel, "detailsDatabaseCard")
        var filler = child(panel, "detailsFiller")

        verifyInfoBlockSpacing(panel)
        verify(!child(panel, "detailsMembersTitle").visible)
        verify(!child(panel, "detailsMembersList").visible)
        verify(filler.visible)
        fuzzyCompare(filler.y, databaseCard.y + databaseCard.height + column.spacing, 0.5)
        fuzzyCompare(filler.y + filler.height, column.height, 0.5)
    }

    function test_singleConversation_growsIntoFillerWhenPanelResizes() {
        var view = createTemporaryObject(viewComponent, testCase)
        var panel = makePanel(view, 600)
        var filler = child(panel, "detailsFiller")
        var initialHeight = filler.height
        verify(initialHeight > 0)

        panel.height = 960
        wait(50)

        verifyInfoBlockSpacing(panel)
        verify(filler.height > initialHeight)
        fuzzyCompare(filler.height, initialHeight + 360, 1)
    }

    function test_groupConversation_keepsMemberListInRemainingHeight() {
        var view = createTemporaryObject(viewComponent, testCase)
        view.currentKind = 2
        view.members = [
            { userName: "alice", name: "Alice Remark" },
            { userName: "bob", name: "Bob" },
            { userName: "carol", name: "Carol" }
        ]
        var panel = makePanel(view, 700)
        var column = child(panel, "detailsColumn")
        var databaseCard = child(panel, "detailsDatabaseCard")
        var membersTitle = child(panel, "detailsMembersTitle")
        var membersList = child(panel, "detailsMembersList")
        var spacing = column.spacing

        verifyInfoBlockSpacing(panel)
        verify(!child(panel, "detailsFiller").visible)
        verify(membersTitle.visible)
        verify(membersList.visible)
        fuzzyCompare(membersTitle.y, databaseCard.y + databaseCard.height + spacing, 0.5)
        fuzzyCompare(membersList.y, membersTitle.y + membersTitle.height + spacing, 0.5)
        fuzzyCompare(membersList.y + membersList.height, column.height, 0.5)
        compare(membersList.count, 3)
    }

    function test_switchingConversation_kindHandsSpareHeightToFiller() {
        var view = createTemporaryObject(viewComponent, testCase)
        view.members = [{ userName: "alice", name: "Alice Remark" }]
        var panel = makePanel(view, 800)
        var membersList = child(panel, "detailsMembersList")

        verify(child(panel, "detailsFiller").visible)
        view.currentKind = 2
        wait(50)
        verifyInfoBlockSpacing(panel)
        verify(membersList.visible)
        verify(!child(panel, "detailsFiller").visible)
        fuzzyCompare(membersList.y + membersList.height, child(panel, "detailsColumn").height, 0.5)

        view.currentKind = 1
        wait(50)
        verifyInfoBlockSpacing(panel)
        verify(child(panel, "detailsFiller").visible)
        verify(!membersList.visible)
    }
}
