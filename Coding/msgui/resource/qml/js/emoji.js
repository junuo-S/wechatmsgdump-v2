.pragma library

var replacementCharacter = "\uFFFC"

function normalizeNewlines(text) {
    return String(text).replace(/\r\n/g, "\n").replace(/\r/g, "\n")
}

function escapeHtml(text) {
    return String(text)
            .replace(/&/g, "&amp;")
            .replace(/</g, "&lt;")
            .replace(/>/g, "&gt;")
            .replace(/"/g, "&quot;")
}

function plainSegment(text) {
    return { kind: "text", text: text !== undefined && text !== null ? String(text) : "" }
}

function buildMarkup(segments, emojiPixelSize, styledText) {
    if (!segments || segments.length === 0)
        return ""
    var size = Math.max(8, Math.round(emojiPixelSize || 20))
    var html = ""
    for (var i = 0; i < segments.length; ++i) {
        var segment = segments[i]
        if (!segment || segment.text === undefined || segment.text === null)
            continue
        if (segment.kind === "emoji" && segment.asset) {
            // Qt's middle alignment centers the inline image on the font
            // baseline, which leaves it visibly low beside CJK glyphs. Top
            // alignment shares the line's top edge and visually centers the
            // emoji with the shorter text.
            html += '<img src="' + escapeHtml(segment.asset) + '" width="' + size +
                    '" height="' + size + '" align="top" />'
            continue
        }
        var escaped = escapeHtml(normalizeNewlines(segment.text)).replace(/\n/g, "<br/>")
        if (styledText) {
            // Text.StyledText cannot elide RichText. Its HTML subset also has no
            // CSS white-space support, so keep spaces visible explicitly.
            html += escaped.replace(/ /g, "&nbsp;").replace(/\t/g, "&nbsp;&nbsp;&nbsp;&nbsp;")
        } else {
            // pre-wrap lets Qt preserve consecutive spaces and tabs without
            // turning ordinary spaces into non-breaking ones, so wrapping works.
            html += '<span style="white-space: pre-wrap;">' + escaped + "</span>"
        }
    }
    return html
}

function richText(segments, emojiPixelSize) {
    return buildMarkup(segments, emojiPixelSize, false)
}

// StyledText keeps single-line elision available while still embedding emoji
// images. It is intended for compact previews, not editable text or wrapping.
function styledText(segments, emojiPixelSize) {
    return buildMarkup(segments, emojiPixelSize, true)
}

function emojiSegment(emoji) {
    if (!emoji)
        return plainSegment("")
    var label = emoji.label !== undefined && emoji.label !== null ? String(emoji.label) : ""
    if (!label || !emoji.emojiAsset)
        return plainSegment(label)
    return {
        kind: "emoji",
        text: label,
        id: emoji.emojiId ? String(emoji.emojiId) : "",
        asset: String(emoji.emojiAsset)
    }
}

function displayName(label) {
    var text = label !== undefined && label !== null ? String(label) : ""
    if (text.length >= 2 && text.charAt(0) === "[" && text.charAt(text.length - 1) === "]")
        return text.substring(1, text.length - 1)
    return text
}

function displaySegmentLength(segment) {
    if (!segment || segment.text === undefined || segment.text === null)
        return 0
    if (segment.kind === "emoji" && segment.asset)
        return 1
    return normalizeNewlines(segment.text).length
}

function displayLength(segments) {
    var length = 0
    if (!segments)
        return 0
    for (var i = 0; i < segments.length; ++i)
        length += displaySegmentLength(segments[i])
    return length
}

function displayText(segments) {
    var result = ""
    if (!segments)
        return result
    for (var i = 0; i < segments.length; ++i) {
        var segment = segments[i]
        if (!segment || segment.text === undefined || segment.text === null)
            continue
        if (segment.kind === "emoji" && segment.asset)
            result += replacementCharacter
        else
            result += normalizeNewlines(segment.text)
    }
    return result
}

// Map a display/document range back to raw text.  A range which intersects an
// inline image includes the complete original alias, never U+FFFC.
function rawRangeForPlain(raw, from, to) {
    var result = ""
    var position = 0
    var index = 0
    while (index < raw.length) {
        var start = index
        var character = raw.charAt(index)
        var normalizedLength = 1
        if (character === "\r") {
            index += raw.charAt(index + 1) === "\n" ? 2 : 1
            character = "\n"
        } else {
            index += 1
        }
        if (position >= from && position < to)
            result += raw.substring(start, index)
        position += normalizedLength
    }
    return result
}

function selectedRaw(segments, selectionStart, selectionEnd) {
    if (!segments)
        return ""
    var start = Math.max(0, Math.floor(selectionStart))
    var end = Math.max(0, Math.floor(selectionEnd))
    if (start > end) {
        var swap = start
        start = end
        end = swap
    }
    if (start === end)
        return ""

    var result = ""
    var position = 0
    for (var i = 0; i < segments.length; ++i) {
        var segment = segments[i]
        var length = displaySegmentLength(segment)
        var segmentEnd = position + length
        if (segmentEnd > start && position < end) {
            if (segment.kind === "emoji" && segment.asset) {
                result += segment.text
            } else {
                var localStart = Math.max(0, start - position)
                var localEnd = Math.min(length, end - position)
                result += rawRangeForPlain(String(segment.text), localStart, localEnd)
            }
        }
        position = segmentEnd
    }
    return result
}
