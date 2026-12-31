package pet.keypip

import android.app.Application
import androidx.test.core.app.ApplicationProvider
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config

@RunWith(RobolectricTestRunner::class)
@Config(sdk = [33], application = PipApp::class)
class TalkServiceTest {
    @Test fun talkPipelineDoesNotDependOnTheSpeechScreen() {
        val app = ApplicationProvider.getApplicationContext<PipApp>()
        app.uiVisible = false
        val service = Robolectric.buildService(PipService::class.java).create().startCommand(0, 1).get()
        assertNotNull(service)
        assertNotNull(app.hub.onTalkLine)
        assertNotNull(app.hub.onAudio)
        app.hub.onTalkLine!!.invoke("""{"v":1,"t":"ptt","ev":"start","sid":1}""")
        assertEquals("Слушаю", app.talk.status)
        assertTrue(app.hub.log.contains("talk service: ptt received in background"))
        service.stopSelf()
    }
}
