import QtQuick
import "../js/emoji.js" as EmojiHtml

// Single-line elidable text with inline emoji images. RichText does not support
// elision, so compact previews use Qt's StyledText HTML subset instead.
Text {
    id: root
    objectName: "emojiElidedText"
    property var segments: []
    property int emojiPixelSize: 14
    property string fallbackText: ""
    readonly property var effectiveSegments: segments && segments.length > 0
                                             ? segments
                                             : (fallbackText.length > 0 ? [EmojiHtml.plainSegment(fallbackText)] : [])
    textFormat: Text.StyledText
    text: EmojiHtml.styledText(effectiveSegments, emojiPixelSize)
    elide: Text.ElideRight
    maximumLineCount: 1
}
