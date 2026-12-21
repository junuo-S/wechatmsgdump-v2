.pragma library

var minimumScale = 0.05
var maximumScale = 8.0

function clampScale(value) {
    var number = Number(value)
    if (!(number > 0))
        return 1
    return Math.max(minimumScale, Math.min(maximumScale, number))
}

function fitContain(imageWidth, imageHeight, viewportWidth, viewportHeight, inset) {
    var imageW = Number(imageWidth)
    var imageH = Number(imageHeight)
    var viewportW = Number(viewportWidth)
    var viewportH = Number(viewportHeight)
    var margin = Math.max(0, Number(inset) || 0)
    if (!(imageW > 0) || !(imageH > 0) || !(viewportW > 0) || !(viewportH > 0))
        return 1
    var availableW = Math.max(1, viewportW - margin * 2)
    var availableH = Math.max(1, viewportH - margin * 2)
    return clampScale(Math.min(availableW / imageW, availableH / imageH))
}

function zoomOffset(contentX, contentY, pointerX, pointerY, oldScale, newScale) {
    if (!(oldScale > 0) || !(newScale > 0))
        return ({ contentX: contentX, contentY: contentY })
    return ({
        contentX: (contentX + pointerX) * newScale / oldScale - pointerX,
        contentY: (contentY + pointerY) * newScale / oldScale - pointerY
    })
}

function clampOffset(value, contentSize, viewportSize) {
    var maximum = Math.max(0, contentSize - viewportSize)
    return Math.max(0, Math.min(maximum, value))
}
