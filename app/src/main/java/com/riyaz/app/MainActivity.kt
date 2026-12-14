package com.riyaz.app

import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.compose.foundation.layout.*
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Modifier
import androidx.compose.ui.unit.dp
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.delay
import kotlinx.coroutines.withContext
import androidx.compose.ui.platform.LocalContext
import kotlin.math.roundToInt

/** Phase 1 test bench: prove the Oboe stream runs and the C++ core responds. */
class MainActivity : ComponentActivity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setContent { MaterialTheme(colorScheme = darkColorScheme()) { Surface { TestBench() } } }
    }
    override fun onDestroy() { NativeAudio.stop(); super.onDestroy() }
}

// Middle Sa choices, octave 3 (typical male range); tanpura strings are tuned around it.
private val SA_CHOICES = listOf("C" to 130.81f, "C#" to 138.59f, "D" to 146.83f,
    "G" to 196.00f, "A" to 220.00f)
private val FIRST_STRINGS = listOf("Pa", "Ma", "Ni", "Sa")

@Composable
private fun TestBench() {
    var running by remember { mutableStateOf(false) }
    var toneOn by remember { mutableStateOf(false) }
    var saHz by remember { mutableFloatStateOf(138.59f) }
    var tanpuraOn by remember { mutableStateOf(false) }
    var firstString by remember { mutableIntStateOf(0) }
    var cycle by remember { mutableFloatStateOf(4f) }
    var humanize by remember { mutableFloatStateOf(0.5f) }
    var sampleCount by remember { mutableIntStateOf(-1) }
    val context = LocalContext.current
    LaunchedEffect(Unit) { sampleCount = withContext(Dispatchers.IO) { TanpuraSamples.load(context) } }
    var cents by remember { mutableFloatStateOf(0f) }
    var info by remember { mutableStateOf(IntArray(5)) }

    LaunchedEffect(running) {
        while (running) { info = NativeAudio.streamInfo(); delay(500) }
    }

    Column(Modifier.fillMaxSize().padding(24.dp), verticalArrangement = Arrangement.spacedBy(16.dp)) {
        Text("Riyaz · engine test bench", style = MaterialTheme.typography.titleLarge)

        Button(onClick = {
            running = if (running) { NativeAudio.stop(); false } else {
                NativeAudio.setSaHz(saHz); NativeAudio.start()
            }
        }) { Text(if (running) "Stop engine" else "Start engine") }

        Row(verticalAlignment = androidx.compose.ui.Alignment.CenterVertically) {
            Text("Sa test tone", Modifier.weight(1f))
            Switch(checked = toneOn, enabled = running, onCheckedChange = {
                toneOn = it; NativeAudio.setToneEnabled(it)
            })
        }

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

        HorizontalDivider()
        Row(verticalAlignment = androidx.compose.ui.Alignment.CenterVertically) {
            Text("Tanpura", Modifier.weight(1f), style = MaterialTheme.typography.titleMedium)
            Switch(checked = tanpuraOn, enabled = running && sampleCount > 0, onCheckedChange = {
                tanpuraOn = it; NativeAudio.setTanpuraEnabled(it)
            })
        }
        Text(when {
            sampleCount < 0 -> "Loading tanpura samples…"
            sampleCount == 0 -> "No tanpura samples: add WAVs to app/src/main/assets/tanpura/"
            else -> "$sampleCount tanpura plucks loaded"
        }, style = MaterialTheme.typography.bodySmall)
        Text("First string")
        Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            FIRST_STRINGS.forEachIndexed { i, name ->
                FilterChip(selected = firstString == i, onClick = {
                    firstString = i; NativeAudio.setTanpuraFirstString(i)
                }, label = { Text(name) })
            }
        }
        Text("Cycle: ${"%.1f".format(cycle)} s")
        Slider(value = cycle, valueRange = 1.5f..10f, onValueChange = {
            cycle = it; NativeAudio.setTanpuraCycleSeconds(it)
        })
        Text("Humanize: ${(humanize * 100).roundToInt()}%")
        Slider(value = humanize, valueRange = 0f..1f, onValueChange = {
            humanize = it; NativeAudio.setTanpuraHumanize(it)
        })

        if (running) {
            val latencyMs = if (info[0] > 0) info[2] * 1000f / info[0] else 0f
            Text("${if (info[3] == 1) "AAudio" else "OpenSL ES"} · ${info[0]} Hz · " +
                 "burst ${info[1]} · buffer ${info[2]} (${"%.1f".format(latencyMs)} ms) · xruns ${info[4]}",
                 style = MaterialTheme.typography.bodySmall)
        }
    }
}
