package pet.keypip

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

class GattQueueTest {
    @Test fun operationsDoNotOverlap() {
        val delayed = mutableListOf<() -> Unit>()
        val log = mutableListOf<String>()
        val q = GattQueue({ _, job -> delayed.add(job) }, { log.add(it) })
        val order = mutableListOf<String>()
        q.add("mtu") { order.add("mtu"); true }
        q.add("cccd-audio") { order.add("cccd-audio"); true }
        q.add("cccd-nus") { order.add("cccd-nus"); true }
        assertEquals(listOf("mtu"), order)
        assertTrue(q.busy)
        q.done()
        assertEquals(listOf("mtu", "cccd-audio"), order)
        q.done()
        assertEquals(listOf("mtu", "cccd-audio", "cccd-nus"), order)
        q.done()
        assertFalse(q.busy)
        assertEquals(1, q.maxBusy)
    }

    @Test fun failedStartRetriesThenContinues() {
        val delayed = mutableListOf<() -> Unit>()
        val q = GattQueue({ _, job -> delayed.add(job) }, {})
        var tries = 0
        var second = false
        q.add("cccd") { tries++; tries >= 2 }
        q.add("next") { second = true; true }
        assertEquals(1, tries)
        assertFalse(second)
        delayed.removeAt(0).invoke()
        assertEquals(2, tries)
        assertTrue(q.busy)
        q.done()
        assertTrue(second)
        assertEquals(1, q.maxBusy)
    }
}
