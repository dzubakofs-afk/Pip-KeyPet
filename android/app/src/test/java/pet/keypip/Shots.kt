package pet.keypip

import app.cash.paparazzi.DeviceConfig
import app.cash.paparazzi.Paparazzi
import org.junit.Rule
import org.junit.Test

class Shots {
    @get:Rule val paparazzi = Paparazzi(deviceConfig = DeviceConfig.PIXEL_5)

    private val live = PipState(mood = "happy", bat = 82, chg = true, loc = "Алматы", snake = 12, mine = 40, maze = 2, heap = 90000, crash = "питание", fw = "1.4.0")

    @Test fun pairingSearching() = snap { PairScreen(Phase.Searching, {}, {}) }
    @Test fun pairingOff() = snap { PairScreen(Phase.Off, {}, {}) }
    @Test fun pairingLost() = snap { PairScreen(Phase.Lost, {}, {}) }
    @Test fun pairingConnected() = snap { PairScreen(Phase.Connected, {}, {}) }
    @Test fun home() = snap { HomeScreen(live, Phase.Connected, {}, {}) {} }
    @Test fun weather() = snap { WeatherScreen(live, true, {}) {} }
    @Test fun look() = snap { LookScreen(live.copy(menu = 0, theme = 1), {}, {}, {}) }
    @Test fun games() = snap { GamesScreen(live, {}) {} }
    @Test fun settings() = snap { SettingsScreen(live, {}, {}, {}, {}, {}, {}, {}, {}) }
    @Test fun about() = snap { AboutScreen(live) }

    private fun snap(content: @androidx.compose.runtime.Composable () -> Unit) {
        paparazzi.snapshot { PipTheme { content() } }
    }
}
