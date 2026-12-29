package pet.keypip

import androidx.compose.ui.test.assertIsDisplayed
import androidx.compose.ui.test.junit4.createAndroidComposeRule
import androidx.compose.ui.test.onNodeWithContentDescription
import androidx.compose.ui.test.onNodeWithTag
import androidx.compose.ui.test.onNodeWithText
import androidx.compose.ui.test.performClick
import androidx.compose.ui.test.performScrollTo
import org.junit.Assert.assertTrue
import org.junit.Rule
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config

@RunWith(RobolectricTestRunner::class)
@Config(sdk = [33], application = PipApp::class)
class BackTest {
    @get:Rule
    val rule = createAndroidComposeRule<MainActivity>()

    private fun hub() = (rule.activity.application as PipApp).hub

    @Test
    fun pairingBackExits() {
        rule.onNodeWithText("На Пипе откройте Bluetooth и нажмите верхнюю кнопку: две минуты он виден новым. Ниже все устройства рядом. Пип подсвечен.").assertIsDisplayed()
        rule.activity.onBackPressedDispatcher.onBackPressed()
        assertTrue(rule.activity.isFinishing)
    }

    @Test
    fun everyScreenLeavesBySystemBackAndAboutByArrow() {
        rule.waitForIdle()
        hub().useDemo()
        rule.waitForIdle()
        rule.onNodeWithTag("title-Дом").assertIsDisplayed()

        rule.onNodeWithTag("tab-weather").performClick()
        rule.waitForIdle()
        rule.onNodeWithText("На Пипе ещё нет сводки").performScrollTo().assertIsDisplayed()
        rule.onNodeWithTag("tab-home").performClick()
        rule.waitForIdle()
        rule.onNodeWithTag("title-Дом").assertIsDisplayed()
        leaveTab("weather", "На Пипе ещё нет сводки")
        leaveTab("look", "Оформление")
        leaveTab("games", "Шарик")
        leaveTab("settings", "Звук зарядки")

        rule.onNodeWithTag("tab-settings").performClick()
        rule.waitForIdle()
        rule.onNodeWithText("О Пипе").performScrollTo().performClick()
        rule.waitForIdle()
        rule.onNodeWithText("Прошивка").performScrollTo().assertIsDisplayed()
        rule.onNodeWithContentDescription("назад").performClick()
        rule.waitForIdle()
        rule.onNodeWithTag("title-Настройки").performScrollTo().assertIsDisplayed()
        rule.activity.onBackPressedDispatcher.onBackPressed()
        rule.waitForIdle()
        rule.onNodeWithTag("title-Дом").assertIsDisplayed()

        rule.onNodeWithTag("tab-settings").performClick()
        rule.waitForIdle()
        rule.onNodeWithText("О Пипе").performScrollTo().performClick()
        rule.waitForIdle()
        rule.activity.onBackPressedDispatcher.onBackPressed()
        rule.waitForIdle()
        rule.onNodeWithText("Звук зарядки").performScrollTo().assertIsDisplayed()
        rule.activity.onBackPressedDispatcher.onBackPressed()
        rule.waitForIdle()
        rule.onNodeWithTag("title-Дом").performScrollTo().assertIsDisplayed()

        rule.activity.onBackPressedDispatcher.onBackPressed()
        assertTrue(rule.activity.isFinishing)
    }

    private fun leaveTab(tag: String, marker: String) {
        rule.onNodeWithTag("tab-$tag").performClick()
        rule.waitForIdle()
        rule.onNodeWithText(marker).performScrollTo().assertIsDisplayed()
        rule.activity.onBackPressedDispatcher.onBackPressed()
        rule.waitForIdle()
        rule.onNodeWithTag("title-Дом").assertIsDisplayed()
    }
}
