package com.pitaya.nativeapp

import androidx.test.ext.junit.runners.AndroidJUnit4
import org.junit.Test
import org.junit.Assert.assertEquals
import org.junit.runner.RunWith
import java.io.ByteArrayInputStream
import java.io.IOException

@RunWith(AndroidJUnit4::class)
class AssetSampleTest {
    @Test fun countsOnlyAndBoundsReads(){
        val sample=AssetSample()
        sample.add{ByteArrayInputStream(byteArrayOf(137.toByte(),80,78,71,13,10,26,10))}
        sample.add{ByteArrayInputStream(byteArrayOf(1,2,3))}
        sample.add{throw IOException("not a diagnostic field")}
        assertEquals("1 1 1",sample.toString())
        repeat(30){sample.add{ByteArrayInputStream(byteArrayOf())}}
        assertEquals("1 14 1",sample.toString())
    }
}
