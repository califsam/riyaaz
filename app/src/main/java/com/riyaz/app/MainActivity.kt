package com.riyaz.app

import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.compose.foundation.horizontalScroll
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.unit.dp
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.delay
import kotlinx.coroutines.withContext
import kotlin.math.roundToInt

/** Engine test bench: global Sa, two independent tanpuras, stream stats. */
class MainActivity : ComponentActivity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setContent { MaterialTheme(colorScheme = darkColorScheme()) { Surface { TestBench() } } }
    }
    override fun onDestroy() { NativeAudio.stop(); super.onDestroy() }
}

// Middle Sa choices (C#3 is a common male Sa, G#3 a common female Sa).
private val SA_CHOICES = listOf("C" to 130.81f, "C#" to 138.59f, "D" to 146.83f,
    "G#" to 207.65f, "A" to 220.00f)
// Order matches TanpuraSampler::FirstString.
private val FIRST_STRINGS = listOf("Pa", "Ma", "Ni", "Sa", "Re", "Ga", "Dha")

@Composable
private fun TestBench() {
    var running by remember { mutableStateOf(false) }
    var toneOn by remember { mutableStateOf(false) }
    var saHz by remember { mutableFloatStateOf(138.59f) }
    var cents by remember { mutableFloatStateOf(0f) }
    var sampleCount by remember { mutableIntStateOf(-1) }
    var info by remember { mutableStateOf(IntArray(5)) }
    val context = LocalContext.current

    LaunchedEffect(Unit) { sampleCount = withContext(Dispatchers.IO) { TanpuraSamples.load(context) } }
    LaunchedEffect(running) { while (running) { info = NativeAudio.streamInfo(); delay(500) } }

    Column(Modifier.fillMaxSize().verticalScroll(rememberScrollState()).padding(24.dp),
           verticalArrangement = Arrangement.spacedBy(14.dp)) {
        Text("Riyaz · engine test bench", style = MaterialTheme.typography.titleLarge)

        Button(onClick = {
            running = if (running) { NativeAudio.stop(); false } else {
                NativeAudio.setSaHz(saHz); NativeAudio.start()
            }
        }) { Text(if (running) "Stop engine" else "Start engine") }

        Text("Sa (base pitch)")
        Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            SA_CHOICES.forEach { (name, hz) ->
                FilterChip(selected = saHz == hz, onClick = { saHz = hz; NativeAudio.setSaHz(hz) },
                    label = { Text(name) })
            }
        }
        Text("Fine tune: ${cents.roundToInt()} cents")
        Slider(value = cents, valueRange = -100f..100f, onValueChange = {
            cents = it; NativeAudio.setFineCents(it)
        })

        Text(when {
            sampleCount < 0 -> "Loading tanpura samples…"
            sampleCount == 0 -> "No tanpura samples: add WAVs to app/src/main/assets/tanpura/"
            else -> "$sampleCount tanpura plucks loaded"
        }, style = MaterialTheme.typography.bodySmall)

        // Defaults mirror the engine: Tanpura 1 = Pa, left; Tanpura 2 = Ni, right.
        TanpuraPanel(0, "Tanpura 1", defaultFirst = 0, defaultPan = -0.45f, enabled = running && sampleCount > 0)
        TanpuraPanel(1, "Tanpura 2", defaultFirst = 2, defaultPan = 0.45f, enabled = running && sampleCount > 0)

        HorizontalDivider()
        Row(verticalAlignment = Alignment.CenterVertically) {
            Text("Sa test tone", Modifier.weight(1f))
            Switch(checked = toneOn, enabled = running, onCheckedChange = {
                toneOn = it; NativeAudio.setToneEnabled(it)
            })
        }
        if (running) {
            val latencyMs = if (info[0] > 0) info[2] * 1000f / info[0] else 0f
            Text("${if (info[3] == 1) "AAudio" else "OpenSL ES"} · ${info[0]} Hz · " +
                 "burst ${info[1]} · buffer ${info[2]} (${"%.1f".format(latencyMs)} ms) · xruns ${info[4]}",
                 style = MaterialTheme.typography.bodySmall)
        }
    }
}

@Composable
private fun TanpuraPanel(t: Int, title: String, defaultFirst: Int, defaultPan: Float, enabled: Boolean) {
    var on by remember { mutableStateOf(false) }
    var first by remember { mutableIntStateOf(defaultFirst) }
    var beats by remember { mutableIntStateOf(5) }
    var cycle by remember { mutableFloatStateOf(3.5f) }
    var level by remember { mutableFloatStateOf(0.8f) }
    var pan by remember { mutableFloatStateOf(defaultPan) }
    var humanize by remember { mutableFloatStateOf(0.5f) }

    LaunchedEffect(Unit) { NativeAudio.setTanpuraCycleSeconds(t, cycle) }

    ElevatedCard(Modifier.fillMaxWidth()) {
        Column(Modifier.padding(16.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
            Row(verticalAlignment = Alignment.CenterVertically) {
                Text(title, Modifier.weight(1f), style = MaterialTheme.typography.titleMedium)
                Switch(checked = on, enabled = enabled, onCheckedChange = {
                    on = it; NativeAudio.setTanpuraEnabled(t, it)
                })
            }
            Text("First string")
            Row(Modifier.horizontalScroll(rememberScrollState()), horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                FIRST_STRINGS.forEachIndexed { i, name ->
                    FilterChip(selected = first == i, onClick = {
                        first = i; NativeAudio.setTanpuraFirstString(t, i)
                    }, label = { Text(name) })
                }
            }
            Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                Text("Pattern")
                listOf(5, 6).forEach { b ->
                    FilterChip(selected = beats == b, onClick = {
                        beats = b; NativeAudio.setTanpuraPatternBeats(t, b)
                    }, label = { Text("$b-beat") })
                }
            }
            Text("Cycle: ${"%.1f".format(cycle)} s")
            Slider(value = cycle, valueRange = 1.5f..10f, onValueChange = {
                cycle = it; NativeAudio.setTanpuraCycleSeconds(t, it)
            })
            Text("Level: ${(level * 100).roundToInt()}%")
            Slider(value = level, valueRange = 0f..1f, onValueChange = {
                level = it; NativeAudio.setTanpuraLevel(t, it)
            })
            Text("Pan: ${if (pan < -0.05f) "L ${(-pan * 100).roundToInt()}" else if (pan > 0.05f) "R ${(pan * 100).roundToInt()}" else "centre"}")
            Slider(value = pan, valueRange = -1f..1f, onValueChange = {
                pan = it; NativeAudio.setTanpuraPan(t, it)
            })
            Text("Humanize: ${(humanize * 100).roundToInt()}%")
            Slider(value = humanize, valueRange = 0f..1f, onValueChange = {
                humanize = it; NativeAudio.setTanpuraHumanize(t, it)
            })
        }
    }
}
