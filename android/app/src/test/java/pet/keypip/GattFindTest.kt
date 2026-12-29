package pet.keypip

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

class GattFindTest {
    @Test fun missingThenPresentAfterRefresh() {
        assertEquals(UartStep.Refresh, uartStep(hasNus = false, alreadyRefreshed = false))
        assertEquals(UartStep.Ready, uartStep(hasNus = true, alreadyRefreshed = true))
    }

    @Test fun missingForGoodStopsAndDoesNotRefreshAgain() {
        assertEquals(UartStep.Refresh, uartStep(false, false))
        assertEquals(UartStep.Stop, uartStep(false, true))
    }

    @Test fun wrongSavedAddressIsRejected() {
        assertFalse(savedAddressConfirmed("00:00:00:06:83:C1", listOf("C4:12:34:56:78:9A")))
        assertFalse(savedAddressConfirmed("not-a-mac", listOf("C4:12:34:56:78:9A")))
        assertTrue(savedAddressConfirmed("C4:12:34:56:78:9A", listOf("c4:12:34:56:78:9a")))
    }
}
