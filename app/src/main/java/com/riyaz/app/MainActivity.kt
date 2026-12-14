package com.riyaz.app

import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.compose.foundation.layout.*
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Modifier
import androidx.compose.ui.unit.dp
import kotlinx.coroutines.delay
import kotlin.math.roundToInt

/** Phase 1 test bench: prove the Oboe stream runs and the C++ core responds. */
class MainActivity : ComponentActivity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setContent { MaterialTheme(colorScheme = darkColorScheme()) { Surface { TestBench() } } }
    }
    override fun onDestroy() { NativeAudio.stop(); super.onDestroy() }
}

private val SA_CHOICES = listOf("C" to 261.63f, "C#" to 277.18f, "D" to 293.66f,
    "A#" to 233.08f, "B" to 246.94f)

@Composable
private fun TestBench() {
    var running by remember { mutableStateOf(false) }
    var toneOn by remember { mutableStateOf(false) }
    var saHz by remember { mutableFloatStateOf(261.63f) }
    var cents by remember { mutableFloatStateOf(0f) }
    var info by remember { mutableStateOf(IntArray(5)) }

    LaunchedEffect(running) {
        while (running) { info = NativeAudio.streamInfo(); delay(500) }
    }

    Column(Modifier.fillMaxSize().padding(24.dp), verticalArrangement = Arrangement.spacedBy(16.dp)) {
        Text("Riyaz · Phase 1 engine test", style = MaterialTheme.typography.titleLarge)

        Button(onClick = {
            running = if (running) { NativeAudio.stop(); false } else NativeAudio.start()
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
            cents = it; NativeAudio.setToneCents(it)
        })

        if (running) {
            val latencyMs = if (info[0] > 0) info[2] * 1000f / info[0] else 0f
            Text("${if (info[3] == 1) "AAudio" else "OpenSL ES"} · ${info[0]} Hz · " +
                 "burst ${info[1]} · buffer ${info[2]} (${"%.1f".format(latencyMs)} ms) · xruns ${info[4]}",
                 style = MaterialTheme.typography.bodySmall)
        }
    }
}
