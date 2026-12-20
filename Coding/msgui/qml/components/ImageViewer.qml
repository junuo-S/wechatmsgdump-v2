import QtQuick
import QtQuick.Controls
import "../js/imageviewermath.js" as ViewerMath
import "../theme"

Rectangle {
    id: root
    objectName: "imageViewer"
    property url imageSource: ""
    property string placeholderText: ""
    property string errorText: ""
    property real scale: 1
    property bool autoFit: true
    readonly property bool imageReady: viewerImage.status === Image.Ready
    implicitWidth: 640
    implicitHeight: 420
    color: Theme.chatBackground
    radius: Theme.radiusSmall
    clip: true

    function canFit() {
        return viewerImage.status === Image.Ready
            && viewerImage.implicitWidth > 0
            && viewerImage.implicitHeight > 0
            && flick.width > 0
            && flick.height > 0
    }

    function applyFit() {
        if (!canFit())
            return
        autoFit = true
        scale = ViewerMath.fitContain(viewerImage.implicitWidth, viewerImage.implicitHeight, flick.width, flick.height, 16)
        flick.contentX = 0
        flick.contentY = 0
    }

    function resetView() {
        autoFit = true
        if (canFit())
            applyFit()
        else
            scale = 1
    }

    function zoomBy(factor, pointerX, pointerY) {
        if (viewerImage.status !== Image.Ready)
            return
        var oldScale = scale
        var newScale = ViewerMath.clampScale(oldScale * factor)
        if (Math.abs(newScale - oldScale) < 0.0001)
            return
        var target = ViewerMath.zoomOffset(flick.contentX, flick.contentY, pointerX, pointerY, oldScale, newScale)
        autoFit = false
        scale = newScale
        Qt.callLater(function() {
            flick.contentX = ViewerMath.clampOffset(target.contentX, flick.contentWidth, flick.width)
            flick.contentY = ViewerMath.clampOffset(target.contentY, flick.contentHeight, flick.height)
        })
    }

    function zoomIn() {
        zoomBy(1.25, flick.width / 2, flick.height / 2)
    }

    function zoomOut() {
        zoomBy(1 / 1.25, flick.width / 2, flick.height / 2)
    }

    onWidthChanged: {
        if (autoFit)
            Qt.callLater(applyFit)
    }

    onHeightChanged: {
        if (autoFit)
            Qt.callLater(applyFit)
    }

    onImageSourceChanged: {
        autoFit = true
        scale = 1
        flick.contentX = 0
        flick.contentY = 0
        Qt.callLater(applyFit)
    }

    Flickable {
        id: flick
        objectName: "viewerFlick"
        anchors.fill: parent
        clip: true
        contentWidth: Math.max(width, viewerImage.width)
        contentHeight: Math.max(height, viewerImage.height)
        boundsBehavior: Flickable.StopAtBounds
        interactive: root.imageReady
        onWidthChanged: {
            if (root.autoFit)
                Qt.callLater(root.applyFit)
        }
        onHeightChanged: {
            if (root.autoFit)
                Qt.callLater(root.applyFit)
        }

        Image {
            id: viewerImage
            objectName: "viewerImage"
            source: root.imageSource
            width: Math.max(0, implicitWidth * root.scale)
            height: Math.max(0, implicitHeight * root.scale)
            x: Math.max(0, (flick.width - width) / 2)
            y: Math.max(0, (flick.height - height) / 2)
            fillMode: Image.PreserveAspectFit
            smooth: true
            cache: false

            onStatusChanged: {
                if (status === Image.Ready && root.autoFit)
                    Qt.callLater(root.applyFit)
            }
            onImplicitWidthChanged: {
                if (status === Image.Ready && root.autoFit)
                    Qt.callLater(root.applyFit)
            }
            onImplicitHeightChanged: {
                if (status === Image.Ready && root.autoFit)
                    Qt.callLater(root.applyFit)
            }
        }
    }

    Text {
        objectName: "viewerPlaceholder"
        anchors.centerIn: parent
        width: Math.min(parent.width - 40, 480)
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.WordWrap
        visible: !root.imageReady
        text: root.errorText.length > 0 ? root.errorText : root.placeholderText
        color: root.errorText.length > 0 ? Theme.danger : Theme.textSecondary
        font.pixelSize: Theme.fontSmall
    }

    WheelHandler {
        acceptedModifiers: Qt.NoModifier
        onWheel: function(event) {
            if (viewerImage.status !== Image.Ready)
                return
            var delta = event.angleDelta.y
            if (delta === 0)
                return
            var point = flick.mapFromItem(root, event.x, event.y)
            root.zoomBy(delta > 0 ? 1.15 : 1 / 1.15, point.x, point.y)
            event.accepted = true
        }
    }
}
