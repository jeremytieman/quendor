package org.quendor.app

import org.junit.Assert.assertEquals
import org.junit.Test

class RunStateTest {
    @Test
    fun matchesCoreEnumOrder() {
        assertEquals(0, RunState.RUNNING)
        assertEquals(1, RunState.QUIT)
        assertEquals(2, RunState.ERROR)
        assertEquals(3, RunState.NEED_INPUT)
    }
}
