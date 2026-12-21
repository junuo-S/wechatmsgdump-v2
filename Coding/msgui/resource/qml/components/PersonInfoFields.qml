import QtQuick
import QtQuick.Layouts
import "../theme"

// Label/value rows for a resolved person identity.
//
// The person card and the contact details pane show the same rows, but each
// decides which rows apply; this component owns only the rendering so the two
// surfaces cannot drift apart visually.
ColumnLayout {
    id: fields
    property var rows: []
    property int labelWidth: 62
    property int rowSpacing: 6

    spacing: fields.rowSpacing

    Repeater {
        model: fields.rows

        delegate: RowLayout {
            required property var modelData
            Layout.fillWidth: true
            spacing: 10

            Text {
                Layout.preferredWidth: fields.labelWidth
                text: modelData.label
                color: Theme.textSecondary
                font.pixelSize: 11
                elide: Text.ElideRight
            }

            Text {
                Layout.fillWidth: true
                text: modelData.value
                color: Theme.textRegular
                font.pixelSize: 11
                wrapMode: Text.WrapAnywhere
            }
        }
    }
}
