package com.duddex.tandemsynth

import android.content.res.AssetManager
import androidx.compose.foundation.text.BasicText
import androidx.compose.runtime.Composable
import androidx.compose.runtime.remember
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.font.Font
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.sp

val Cream = Color(0xffefe6cc)
val Ink = Color(0xff101b1e)
val Enamel = Color(0xff17333a)
val Orange = Color(0xfff09a4a)
val Amber = Color(0xffffb347)
val Red = Color(0xffff3b30)
val Frame = Color(0xff6f8a8c)

class Fonts(assets: AssetManager) {
    val condensed = FontFamily(
        Font("fonts/BarlowCondensed-SemiBold.ttf", assets, FontWeight.SemiBold),
        Font("fonts/BarlowCondensed-Bold.ttf", assets, FontWeight.Bold),
    )
    val wide = FontFamily(Font("fonts/Michroma-Regular.ttf", assets))
}

@Composable
fun rememberFonts(): Fonts {
    val assets = LocalContext.current.assets
    return remember(assets) { Fonts(assets) }
}

/** One line of panel lettering. Sizes are in design units. */
@Composable
fun Label(
    text: String,
    size: Float,
    family: FontFamily,
    modifier: Modifier = Modifier,
    color: Color = Cream,
    spacing: Float = 1.2f,
    weight: FontWeight = FontWeight.SemiBold,
) {
    BasicText(
        text = text,
        modifier = modifier,
        maxLines = 1,
        softWrap = false,
        style = TextStyle(
            color = color,
            fontFamily = family,
            fontWeight = weight,
            fontSize = size.sp,
            letterSpacing = spacing.sp,
            textAlign = TextAlign.Center,
        ),
    )
}
