package com.pitaya.nativeapp

import android.content.Context
import android.view.View
import androidx.test.core.app.ActivityScenario
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.platform.app.InstrumentationRegistry
import org.junit.Assert.*
import org.junit.Test
import org.junit.runner.RunWith

@RunWith(AndroidJUnit4::class)
class SetupTest {
    private fun find(activity:MainActivity,label:String):View {
        val found=ArrayList<View>()
        activity.window.decorView.findViewsWithText(found,label,View.FIND_VIEWS_WITH_TEXT)
        return found.firstOrNull{it is android.widget.TextView && it.text.toString()==label} ?: error("Missing $label")
    }
    @Test fun welcomeAndSettingsNavigation(){
        val context=InstrumentationRegistry.getInstrumentation().targetContext
        val prefs=context.getSharedPreferences("pitaya_ui",Context.MODE_PRIVATE)
        val previous=prefs.getBoolean("setup_done",false)
        prefs.edit().putBoolean("setup_done",false).commit()
        try {
            ActivityScenario.launch(MainActivity::class.java).use{scenario->
                scenario.onActivity{a->
                    if(GameStore(a).list().isEmpty()){
                        find(a,"Configurar").performClick()
                        assertNotNull(find(a,"Acesso aos arquivos"))
                        find(a,"Continuar").performClick()
                        assertNotNull(find(a,"Seus jogos do Vita"))
                        find(a,"Continuar").performClick()
                        assertNotNull(find(a,"Teste de gráficos"))
                        find(a,"Continuar").performClick()
                        assertNotNull(find(a,"Onde estão seus jogos?"))
                        find(a,"Concluir").performClick()
                    }
                    find(a,"⚙").performClick()
                    assertNotNull(find(a,"Pasta de jogos"))
                    find(a,"☰").performClick()
                    find(a,"◈    Gráficos").performClick()
                    assertNotNull(find(a,"Teste Vulkan"))
                }
            }
        }finally{prefs.edit().putBoolean("setup_done",previous).commit()}
    }
}
