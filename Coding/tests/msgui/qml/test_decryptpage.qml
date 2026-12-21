import QtQuick
import QtTest
import "../../../msgui/resource/qml/pages"

// Regression tests for the decrypt landing page. The page is injected with
// the controller and viewer objects, so stubs keep these tests independent of
// the core library. They cover the contract the page relies on: the injected
// controller is the one it binds to, the two actions follow the busy state,
// and decryption results are forwarded to the page and the viewer.
TestCase {
    id: testCase
    name: "DecryptPage"
    when: windowShown
    visible: true
    width: 800
    height: 900

    Component {
        id: pageComponent
        Item {
            id: host
            width: 760
            height: 860
            visible: true
            property alias page: page
            property alias controller: controllerStub
            property alias viewer: viewerStub

            DecryptPage {
                id: page
                anchors.fill: parent
                decryptController: controllerStub
                view: viewerStub
            }

            QtObject {
                id: controllerStub
                property string version: "0.2.0"
                property string versionText: "WeChat 4.0"
                property string wxid: "fixture-account"
                property string installPath: "D:/fixture/WeChat"
                property string dataPath: "D:/fixture/WeChat/data"
                property bool busy: false
                property real progress: 0.25
                property string stageText: "Decrypting"
                property int readCount: 0
                property int startCount: 0
                property int cancelCount: 0
                signal succeeded(string outputPath, int done, int total)
                signal failed(string message)
                signal environmentChanged()
                signal stageChanged()

                function readWeChatProcess() {
                    readCount += 1
                }

                function startDecrypt() {
                    startCount += 1
                }

                function cancelDecrypt() {
                    cancelCount += 1
                }
            }

            QtObject {
                id: viewerStub
                property bool detected: false
                property string state: "idle"
                property string errorText: ""
                property string detectedPath: ""
                property string detectedSource: ""
                property int closeCount: 0
                property string lastProbe: ""

                function closeDatabase() {
                    closeCount += 1
                }

                function probeExisting(wxid) {
                    lastProbe = wxid
                }
            }
        }
    }

    function byName(item, name) {
        var child = findChild(item, name)
        verify(child !== null, "missing decrypt page child: " + name)
        return child
    }

    function makeHost() {
        var host = createTemporaryObject(pageComponent, testCase)
        verify(host !== null, "failed to create DecryptPage")
        wait(0)
        return host
    }

    function test_injectedControllerIsTheBoundController() {
        var host = makeHost()
        var page = host.page
        verify(page.decryptController === host.controller)
        verify(page.view === host.viewer)
        verify(byName(page, "startDecryptButton").visible)
        verify(!byName(page, "cancelDecryptButton").visible)
    }

    function test_refreshReadsEnvironmentWhenIdle() {
        var host = makeHost()
        var page = host.page
        var controller = host.controller
        var refresh = byName(page, "environmentRefreshButton")
        controller.readCount = 0
        mouseClick(refresh)
        wait(0)
        compare(controller.readCount, 1)
    }

    function test_refreshIsIgnoredWhileBusy() {
        var host = makeHost()
        var page = host.page
        var controller = host.controller
        controller.busy = true
        wait(0)
        var refresh = byName(page, "environmentRefreshButton")
        controller.readCount = 0
        mouseClick(refresh)
        wait(0)
        compare(controller.readCount, 0)
    }

    function test_busyStateSwitchesActionsAndCancelReachesController() {
        var host = makeHost()
        var page = host.page
        var controller = host.controller
        var start = byName(page, "startDecryptButton")
        var cancel = byName(page, "cancelDecryptButton")
        verify(start.visible)
        verify(!cancel.visible)

        controller.busy = true
        wait(0)
        verify(!start.visible)
        verify(cancel.visible)
        mouseClick(cancel)
        wait(0)
        compare(controller.cancelCount, 1)

        controller.busy = false
        wait(0)
        verify(start.visible)
        verify(!cancel.visible)
    }

    function test_startClosesViewerAndStartsDecryption() {
        var host = makeHost()
        var page = host.page
        var controller = host.controller
        var viewer = host.viewer
        mouseClick(byName(page, "startDecryptButton"))
        wait(0)
        compare(viewer.closeCount, 1)
        compare(controller.startCount, 1)
    }

    function test_successShowsResultAndProbesViewer() {
        var host = makeHost()
        var page = host.page
        var controller = host.controller
        var viewer = host.viewer
        controller.wxid = "wxid_probe"
        controller.succeeded("D:/fixture/merged.db", 3, 4)
        wait(0)
        verify(page.resultVisible)
        verify(page.resultSuccess)
        compare(page.resultPath, "D:/fixture/merged.db")
        compare(viewer.lastProbe, "wxid_probe")
    }

    function test_failureShowsMessageWithoutProbingViewer() {
        var host = makeHost()
        var page = host.page
        var controller = host.controller
        var viewer = host.viewer
        controller.failed("fixture failure")
        wait(0)
        verify(page.resultVisible)
        verify(!page.resultSuccess)
        compare(page.resultMessage, "fixture failure")
        compare(page.resultPath, "")
        compare(viewer.lastProbe, "")
    }
}
