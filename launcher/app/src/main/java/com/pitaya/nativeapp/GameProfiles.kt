package com.pitaya.nativeapp

import android.app.AlertDialog
import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.view.MotionEvent
import android.view.View
import android.widget.*
import org.json.JSONObject
import java.io.File
import kotlin.math.hypot

private data class Position(var x:Float,var y:Float)
private class ControlPreview(context:Context, val positions:LinkedHashMap<String,Position>):View(context) {
    private val paint=Paint(Paint.ANTI_ALIAS_FLAG)
    private var active:String?=null
    override fun onDraw(canvas:Canvas) {
        super.onDraw(canvas)
        canvas.drawColor(Color.rgb(21,27,39))
        val r=(width.coerceAtMost(height)*0.085f).coerceAtLeast(12f)
        for((label,p) in positions) {
            paint.color=Color.rgb(198,64,112)
            canvas.drawCircle(p.x*width,p.y*height,r,paint)
            paint.color=Color.WHITE;paint.textAlign=Paint.Align.CENTER;paint.textSize=r*0.65f
            canvas.drawText(label,p.x*width,p.y*height-(paint.ascent()+paint.descent())/2,paint)
        }
    }
    override fun onTouchEvent(event:MotionEvent):Boolean {
        if(width==0 || height==0)return false
        val x=event.x/width;val y=event.y/height
        when(event.actionMasked) {
            MotionEvent.ACTION_DOWN -> {
                active=positions.minByOrNull { (_,p)->hypot((p.x-x)*width,(p.y-y)*height) }?.takeIf { (_,p)->hypot((p.x-x)*width,(p.y-y)*height)<width.coerceAtMost(height)*0.15f }?.key
                return active!=null
            }
            MotionEvent.ACTION_MOVE -> {
                active?.let { positions[it]?.apply { this.x=x.coerceIn(.10f,.90f);this.y=y.coerceIn(.10f,.90f) } }
                invalidate();return active!=null
            }
            MotionEvent.ACTION_UP,MotionEvent.ACTION_CANCEL -> {active=null;performClick();return true}
        }
        return false
    }
    override fun performClick():Boolean {super.performClick();return true}
}
object GameProfiles {
    private fun defaultPositions()=linkedMapOf(
        "L" to Position(.18f,.14f),"R" to Position(.82f,.14f),
        "D" to Position(.17f,.64f),"LS" to Position(.35f,.82f),
        "RS" to Position(.65f,.82f),"△" to Position(.81f,.32f),
        "○" to Position(.90f,.50f),"×" to Position(.81f,.68f),"□" to Position(.72f,.50f)
    )
    fun edit(context:Context,game:Game) {
        val folder=File(context.filesDir,"profiles").apply {mkdirs()}
        val file=File(folder,game.folder.name+".json")
        val saved=runCatching { JSONObject(file.readText()) }.getOrDefault(JSONObject())
        val pos=defaultPositions()
        val controls=saved.optJSONObject("controls")
        for((name,p) in pos)controls?.optJSONObject(name)?.let {
            p.x=it.optDouble("x",p.x.toDouble()).toFloat().coerceIn(.10f,.90f)
            p.y=it.optDouble("y",p.y.toDouble()).toFloat().coerceIn(.10f,.90f)
        }
        val root=LinearLayout(context).apply {orientation=LinearLayout.VERTICAL;setPadding(24,12,24,12)}
        fun info(value:String){root.addView(TextView(context).apply{text=value})}
        info("Perfil planejado (ainda não aplicado ao runtime)")
        val modes=listOf("Adreno 610 / leve","Equilibrado","Qualidade")
        val mode=Spinner(context).apply {
            adapter=ArrayAdapter(context,android.R.layout.simple_spinner_dropdown_item,modes)
            setSelection(saved.optInt("profile",0).coerceIn(0,modes.lastIndex))
        }
        root.addView(mode)
        val resolutions=listOf("360p","480p","960 × 544 (Vita)")
        val resolution=Spinner(context).apply {
            adapter=ArrayAdapter(context,android.R.layout.simple_spinner_dropdown_item,resolutions)
            setSelection(saved.optInt("resolution",2).coerceIn(0,resolutions.lastIndex))
        }
        root.addView(resolution)
        val fsr=Switch(context).apply {text="FSR 1.0 (experimental, desligado por padrão)";isChecked=saved.optBoolean("fsr",false)}
        root.addView(fsr)
        info("FSR disponível apenas no diagnóstico de framebuffer SceDisplay. Arraste os controles na prévia.")
        root.addView(ControlPreview(context,pos),LinearLayout.LayoutParams(-1,(200*context.resources.displayMetrics.density).toInt()))
        AlertDialog.Builder(context).setTitle(game.title).setView(root)
            .setNeutralButton("Testar perfil"){_,_->context.startActivity(android.content.Intent(context,VulkanActivity::class.java).putExtra("sdkGuest",true).putExtra("sdkFsr",fsr.isChecked))}
            .setNegativeButton("Cancelar",null).setPositiveButton("Salvar"){_,_->
                val json=JSONObject().put("profile",mode.selectedItemPosition).put("resolution",resolution.selectedItemPosition).put("fsr",fsr.isChecked)
                val layout=JSONObject()
                for((name,p) in pos)layout.put(name,JSONObject().put("x",p.x.toDouble()).put("y",p.y.toDouble()))
                json.put("controls",layout)
                try {
                    val temp=File(folder,file.name+".tmp")
                    temp.writeText(json.toString(2))
                    check(temp.renameTo(file)) { "Não foi possível salvar" }
                    Toast.makeText(context,"Perfil salvo",Toast.LENGTH_SHORT).show()
                } catch(e:Exception){Toast.makeText(context,e.message,Toast.LENGTH_LONG).show()}
            }.show()
    }
}
