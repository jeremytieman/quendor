package org.quendor.app

import org.junit.Assert.assertEquals
import org.junit.Assert.assertNotNull
import org.junit.Test

class SoundSignatureTest {
    @Test
    fun onSoundTakesSixIntsAndAByteArray() {
        val method = QuendorEngine::class.java.getDeclaredMethod(
            "onSound",
            Int::class.javaPrimitiveType,
            Int::class.javaPrimitiveType,
            Int::class.javaPrimitiveType,
            Int::class.javaPrimitiveType,
            Int::class.javaPrimitiveType,
            Int::class.javaPrimitiveType,
            ByteArray::class.java,
        )
        assertNotNull(method)
        assertEquals(Void.TYPE, method.returnType)
    }
}
