package pet.keypip

import app.cash.paparazzi.DeviceConfig
import app.cash.paparazzi.Paparazzi
import org.junit.Rule
import org.junit.Test

class Shots {
    @get:Rule val paparazzi = Paparazzi(deviceConfig = DeviceConfig.PIXEL_5)

    private val live = PipState(mood = "happy", bat = 82, chg = true, loc = "Москва", snake = 12, mine = 40, maze = 2, tetris = 1800, heap = 90000, crash = "питание", fw = "1.6.8")
    private val sky = WeatherNow(
        city = "Москва", temp = -4, code = 801, hum = 71,
        days = listOf(
            ForecastDay("пн", -2, -7, 801),
            ForecastDay("вт", -1, -6, 803),
            ForecastDay("ср", 0, -5, 500),
            ForecastDay("чт", -3, -8, 601),
            ForecastDay("пт", -4, -9, 800),
        ),
    )

    @Test fun pairingSearching() = snap { PairScreen(Phase.Searching, listOf(Seen("Pip", "AA:BB", -48)), "scan AA:BB rssi=-48 name=Pip", {}, {}, {}) }
    @Test fun pairingOff() = snap { PairScreen(Phase.Off, emptyList(), "bluetooth выключен", {}, {}, {}) }
    @Test fun pairingLost() = snap { PairScreen(Phase.Lost, emptyList(), "gatt status=133", {}, {}, {}) }
    @Test fun pairingConnected() = snap { PairScreen(Phase.Connected, emptyList(), "", {}, {}, {}) }
    @Test fun home() = snap { HomeScreen(live, Phase.Connected, {}, {}) {} }
    @Test fun weather() = snap("weather") { WeatherScreen(live, true, sky, "Сводка на 12:40, отправлена Пипу в 12:40", {}) {} }
    @Test fun look() = snap("look") { LookScreen(live.copy(menu = 0, theme = 1), {}, {}, {}) }
    @Test fun games() = snap("games") { GamesScreen(live, {}) {} }
    @Test fun settings() = snap("settings") { SettingsScreen(live, {}, {}, {}, {}, {}, {}, {}, {}) }
    @Test fun neural() = snap("settings", true) { NeuralScreen({}, {}) }
    @Test fun about() = snap("settings", true) { AboutScreen(live.copy(steps = 1280, up = 11520, fw = "1.6.9"), Phase.Connected, sky) }

    private fun snap(tab: String = "home", back: Boolean = false, content: @androidx.compose.runtime.Composable () -> Unit) {
        paparazzi.snapshot { PipTheme { PipChrome(tab, back) { content() } } }
    }
}
