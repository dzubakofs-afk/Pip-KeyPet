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

    @Test fun scanWithAirConditionersAndTvPicksOnlyPip() {
        val rows = listOf(
            Seen("GR-AC_10001_10_aaaa_SC", "00:00:00:06:7B:F5", -40, provenPip("GR-AC_10001_10_aaaa_SC", false, null)),
            Seen("GR-AC_10001_10_bbbb_SC", "00:00:00:06:83:C1", -42, provenPip("GR-AC_10001_10_bbbb_SC", false, null)),
            Seen("Samsung TV", "D0:03:DF:BC:E5:7B", -60, provenPip("Samsung TV", false, null)),
            Seen("70:B9:50:6F:D7:75", "70:B9:50:6F:D7:75", -75, provenPip(null, false, null)),
            Seen("Pip", "C4:12:34:56:78:9A", -55, provenPip("Pip", true, byteArrayOf('P'.code.toByte(), 'i'.code.toByte()))),
        )
        assertEquals("C4:12:34:56:78:9A", pickProvenPip(rows, "00:00:00:06:83:C1"))
        assertEquals(null, pickProvenPip(rows.filter { !it.pip }, null))
        assertTrue(rows.filter { it.pip }.single().address == "C4:12:34:56:78:9A")
    }

    @Test fun wrongSavedAddressIsRejected() {
        assertFalse(savedAddressConfirmed("00:00:00:06:83:C1", listOf("C4:12:34:56:78:9A")))
        assertFalse(savedAddressConfirmed("not-a-mac", listOf("C4:12:34:56:78:9A")))
        assertTrue(savedAddressConfirmed("C4:12:34:56:78:9A", listOf("c4:12:34:56:78:9a")))
    }
}
