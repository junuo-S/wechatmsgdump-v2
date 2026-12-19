import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

import "../js/imageviewermath.js" as ViewerMath
import "../theme"

Rectangle {
    id: root
    objectName: "imageViewer"
    property url imageSource: ""
    property bool maximized: false
    property string placeholderText: ""
    property string errorText: ""
    property real scale: 1
    property bool autoFit: true
    readonly property bool imageReady: viewerImage.status === Image.Ready
    signal closeRequested()
    signal maximizeRequested()
    implicitWidth: 640
    implicitHeight: 420
    color: Theme.chatBackground
    radius: Theme.radiusSmall
    clip: true

    function applyFit() {
        if (!imageReady || width <= 0)
            return
        scale = ViewerMath.fitWidth(viewerImage.implicitWidth, width)
        flick.contentX = 0
        flick.contentY = 0
    }

    function resetView() {
        autoFit = true
        if (imageReady)
            applyFit()
    }

    function actualSize() {
        if (!imageReady)
            return
        autoFit = false
        scale = 1
        flick.contentX = 0
        flick.contentY = 0
    }

    function zoomBy(factor, pointerX, pointerY) {
        if (!imageReady)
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
        zoomBy(1.25, width / 2, height / 2)
    }

    function zoomOut() {
        zoomBy(1 / 1.25, width / 2, height / 2)
    }

    onWidthChanged: {
        if (autoFit)
            applyFit()
    }

    onImageSourceChanged: {
        autoFit = true
        scale = 1
        flick.contentX = 0
        flick.contentY = 0
        if (imageReady)
            applyFit()
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 38
            color: Theme.cardBackground

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 8
                anchors.rightMargin: 8
                spacing: 6

                ActionButton {
                    objectName: "viewerZoomOut"
                    label: "−"
                    primary: false
                    fontSize: 16
                    Layout.preferredWidth: 32
                    Layout.preferredHeight: 28
                    enabled: root.imageReady
                    onClicked: root.zoomOut()
                }

                Text {
                    objectName: "viewerZoomLabel"
                    Layout.preferredWidth: 52
                    horizontalAlignment: Text.AlignHCenter
                    text: qsTr("%1%").arg(Math.round(root.scale * 100))
                    color: Theme.textSecondary
                    font.pixelSize: Theme.fontSmall
                }

                ActionButton {
                    objectName: "viewerZoomIn"
                    label: "+"
                    primary: false
                    fontSize: 16
                    Layout.preferredWidth: 32
                    Layout.preferredHeight: 28
                    enabled: root.imageReady
                    onClicked: root.zoomIn()
                }

                ActionButton {
                    objectName: "viewerFitWidth"
                    label: qsTr("Fit width")
                    primary: false
                    fontSize: Theme.fontSmall
                    Layout.preferredWidth: 84
                    Layout.preferredHeight: 28
                    enabled: root.imageReady
                    onClicked: root.resetView()
                }

                ActionButton {
                    objectName: "viewerActualSize"
                    label: "1:1"
                    primary: false
                    fontSize: Theme.fontSmall
                    Layout.preferredWidth: 44
                    Layout.preferredHeight: 28
                    enabled: root.imageReady
                    onClicked: root.actualSize()
                }

                Item {
                    Layout.fillWidth: true
                }

                IconButton {
                    objectName: "viewerMaximizeButton"
                    source: root.maximized ? "qrc:/icons/ic_restore.svg" : "qrc:/icons/ic_maximize.svg"
                    iconSize: 18
                    boxSize: 30
                    onClicked: root.maximizeRequested()
                }
            }
        }

        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            Flickable {
                id: flick
                objectName: "viewerFlick"
                anchors.fill: parent
                clip: true
                contentWidth: Math.max(width, viewerImage.width)
                contentHeight: Math.max(height, viewerImage.height)
                boundsBehavior: Flickable.StopAtBounds
                interactive: root.imageReady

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
                            root.applyFit()
                    }

                    onImplicitWidthChanged: {
                        if (status === Image.Ready && root.autoFit)
                            root.applyFit()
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
        }
    }

    WheelHandler {
        acceptedModifiers: Qt.NoModifier
        onWheel: function(event) {
            if (!root.imageReady)
                return
            var delta = event.angleDelta.y
            if (delta === 0)
                return
            var point = flick.mapFromItem(root, event.position.x, event.position.y)
            root.zoomBy(delta > 0 ? 1.15 : 1 / 1.15, point.x, point.y)
            event.accepted = true
        }
    }

    TapHandler {
        acceptedButtons: Qt.LeftButton
        onDoubleTapped: root.resetView()
    }
}
