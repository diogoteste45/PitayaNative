package com.pitaya.nativeapp

import android.animation.ValueAnimator
import android.view.MotionEvent
import android.view.View
import android.view.animation.PathInterpolator

/** Short property animations only; no continuous animation or rendering loop. */
class PitayaMotion(private val preference:()->Boolean){
    companion object{
        val enterCurve=PathInterpolator(0.2f,0f,0f,1f)
        val exitCurve=PathInterpolator(0.4f,0f,1f,1f)
    }
    fun enabled()=preference() && ValueAnimator.areAnimatorsEnabled()
    fun enter(view:View,x:Float,y:Float,duration:Long,delay:Long=0,fade:Boolean=true){
        view.animate().cancel()
        view.alpha=1f;view.translationX=0f;view.translationY=0f
        if(!enabled())return
        view.translationX=x;view.translationY=y
        if(fade)view.alpha=.0f
        view.animate().translationX(0f).translationY(0f).alpha(1f)
            .setStartDelay(delay).setDuration(duration).setInterpolator(enterCurve).start()
    }
    fun hero(view:View){
        view.animate().cancel()
        view.scaleX=1f;view.scaleY=1f;view.rotation=0f
        if(!enabled())return
        view.scaleX=.87f;view.scaleY=.87f;view.rotation=-9f
        view.animate().scaleX(1f).scaleY(1f).rotation(0f).setDuration(340)
            .setInterpolator(PathInterpolator(.18f,.75f,.22f,1f)).start()
    }
    fun press(view:View){
        view.setOnTouchListener{v,event->
            val down=event.actionMasked==MotionEvent.ACTION_DOWN
            val release=event.actionMasked==MotionEvent.ACTION_UP || event.actionMasked==MotionEvent.ACTION_CANCEL ||
                (event.actionMasked==MotionEvent.ACTION_MOVE && (event.x<0 || event.y<0 || event.x>v.width || event.y>v.height))
            if(down||release){
                v.animate().cancel()
                val scale=if(down&&v.isEnabled&&enabled()) .96f else 1f
                if(enabled())v.animate().scaleX(scale).scaleY(scale).setStartDelay(0).setDuration(if(down)85L else 150L).setInterpolator(enterCurve).start()
                else{v.scaleX=1f;v.scaleY=1f}
            }
            false // Preserve normal click, accessibility and scrolling behavior.
        }
    }
}
