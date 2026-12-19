.pragma library

var minimumScale = 0.05
var maximumScale = 8.0

function clampScale(value) {
    var number = Number(value)
    if (!(number > 0))
        return 1
    return Math.max(minimumScale, Math.min(maximumScale, number))
}

function fitWidth(imageWidth, viewportWidth) {
    var image = Number(imageWidth)
    var viewport = Number(viewportWidth)
    if (!(image > 0) || !(viewport > 0))
        return 1
    return clampScale(viewport / image)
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
