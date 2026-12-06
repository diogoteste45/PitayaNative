package com.pitaya.nativeapp

import androidx.test.ext.junit.runners.AndroidJUnit4
import org.junit.Assert.*
import org.junit.Test
import org.junit.runner.RunWith
import java.nio.ByteBuffer
import java.nio.ByteOrder

@RunWith(AndroidJUnit4::class)
class MetadataTest {
    @Test fun titleFromSfo(){
        val b=ByteBuffer.allocate(72).order(ByteOrder.LITTLE_ENDIAN)
        b.putInt(0,0x46535000);b.putInt(8,36);b.putInt(12,48);b.putInt(16,1)
        b.putShort(20,0.toShort());b.putShort(22,0x0204.toShort());b.putInt(24,7);b.putInt(28,8);b.putInt(32,0)
        b.position(36);b.put("TITLE".toByteArray());b.put(0.toByte())
        b.position(48);b.put("Pitaya".toByteArray());b.put(0.toByte())
        assertEquals("Pitaya",VitaMetadata.parse(b.array())["TITLE"])
    }
    @Test fun malformedSfo(){
        try { VitaMetadata.parse(ByteArray(20));fail("Invalid magic accepted") }
        catch(expected:IllegalArgumentException) { }
    }
}
