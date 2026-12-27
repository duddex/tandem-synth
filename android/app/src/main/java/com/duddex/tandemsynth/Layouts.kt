package com.duddex.tandemsynth

import androidx.compose.ui.Modifier
import androidx.compose.ui.layout.layout

/** Turns a child a quarter turn anticlockwise, swapping its width and height. */
fun Modifier.rotateLayout(): Modifier = layout { measurable, constraints ->
    val placeable = measurable.measure(constraints.copy(minWidth = 0, maxWidth = constraints.maxHeight, minHeight = 0, maxHeight = constraints.maxWidth))
    layout(placeable.height, placeable.width) {
        placeable.placeWithLayer(
            x = -(placeable.width - placeable.height) / 2,
            y = -(placeable.height - placeable.width) / 2,
        ) { rotationZ = -90f }
    }
}
