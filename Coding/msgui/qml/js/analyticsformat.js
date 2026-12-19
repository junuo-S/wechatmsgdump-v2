.pragma library

function formatCount(value) {
    var text = String(Math.round(Number(value) || 0))
    var result = ""
    var digits = 0
    for (var i = text.length - 1; i >= 0; --i) {
        result = text.charAt(i) + result
        if (++digits % 3 === 0 && i > 0)
            result = "," + result
    }
    return result
}

function formatDay(value) {
    var text = value === undefined || value === null ? "" : String(value)
    if (text.length >= 10 && text.charAt(4) === "-")
        return text.substring(0, 10)
    var number = Math.round(Number(value) || 0)
    if (number < 10000101)
        return ""
    text = String(number)
    return text.substring(0, 4) + "-" + text.substring(4, 6) + "-" + text.substring(6, 8)
}

function axisDayLabel(value, longSpan) {
    var text = formatDay(value)
    if (text.length < 10)
        return text
    return longSpan === true ? text.substring(0, 7) : text.substring(5, 10)
}

function maxValue(values) {
    var peak = 1
    if (!values)
        return peak
    for (var i = 0; i < values.length; ++i)
        peak = Math.max(peak, Number(values[i]) || 0)
    return peak
}

function seriesIndexAt(x, width, count) {
    var total = Math.max(1, Math.round(Number(count) || 1))
    var slot = width / total
    if (slot <= 0)
        return -1
    var index = Math.floor(x / slot)
    return Math.max(0, Math.min(total - 1, index))
}
