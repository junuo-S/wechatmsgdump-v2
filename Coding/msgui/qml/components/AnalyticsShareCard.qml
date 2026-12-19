import QtQuick
import QtQuick.Layouts

import "../theme"

Rectangle {
    id: shareCard
    objectName: "analyticsShareCard"
    property var report: ({})
    property bool hasReport: false
    property bool includeKeywords: false
    property var view: null
    property var dailySeries: []
    property var hourItems: []
    property var keywordItems: []
    property string scopeText: ""
    property string rangeText: ""
    property string generatedAtText: ""
    width: 720
    height: cardColumn.implicitHeight + 64
    color: Theme.chatBackground

    ColumnLayout {
        id: cardColumn
        x: 32
        y: 32
        width: shareCard.width - 64
        spacing: 12

        RowLayout {
            Layout.fillWidth: true
            spacing: 12

            Text {
                objectName: "shareCardTitle"
                text: qsTr("Chat Analytics")
                color: Theme.textPrimary
                font.pixelSize: 24
                font.bold: true
            }

            Item {
                Layout.fillWidth: true
            }

            ColumnLayout {
                spacing: 2

                Text {
                    text: shareCard.scopeText
                    color: Theme.textPrimary
                    font.pixelSize: Theme.fontNormal
                    horizontalAlignment: Text.AlignRight
                    Layout.alignment: Qt.AlignRight
                }

                Text {
                    text: shareCard.rangeText
                    color: Theme.textSecondary
                    font.pixelSize: Theme.fontSmall
                    horizontalAlignment: Text.AlignRight
                    Layout.alignment: Qt.AlignRight
                }
            }
        }

        Text {
            objectName: "shareCardGeneratedAt"
            text: qsTr("Generated %1").arg(shareCard.generatedAtText)
            color: Theme.textSecondary
            font.pixelSize: Theme.fontSmall
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 1
            color: Theme.inputBorder
        }

        AnalyticsReportContent {
            Layout.fillWidth: true
            report: shareCard.report
            hasReport: shareCard.hasReport
            includeKeywords: shareCard.includeKeywords
            view: shareCard.view
            dailySeries: shareCard.dailySeries
            hourItems: shareCard.hourItems
            keywordItems: shareCard.keywordItems
        }
    }
}
