package com.pitaya.nativeapp

import android.app.Activity
import android.content.Intent
import android.os.Bundle
import android.provider.OpenableColumns
import android.view.View
import android.widget.*
import java.io.File
import java.util.concurrent.Executors

class MainActivity : Activity() {
    private lateinit var games: GameStore
    private lateinit var list: LinearLayout
    private lateinit var status: TextView
    private lateinit var progress: ProgressBar
    private lateinit var vpk: Button
    private lateinit var folder: Button
    private val worker=Executors.newSingleThreadExecutor()
    private var busy=false
    private val logs=StringBuilder()
    private external fun nativeCompile(input:String,output:String):String
    companion object { init { System.loadLibrary("pitaya_android") } }

    override fun onCreate(savedInstanceState:Bundle?) {
        super.onCreate(savedInstanceState)
        games=GameStore(this)
        val layout=LinearLayout(this).apply {orientation=LinearLayout.VERTICAL;setPadding(24,24,24,24)}
        layout.addView(TextView(this).apply { text="Pitaya Native"; textSize=28f })
        layout.addView(TextView(this).apply { text="Experimental PS Vita recompiler — game execution unavailable" })
        fun button(text:String,action:()->Unit)=Button(this).apply {this.text=text;setOnClickListener{action()};layout.addView(this)}
        vpk=button("Importar VPK"){startActivityForResult(Intent(Intent.ACTION_OPEN_DOCUMENT).apply {type="*/*";addCategory(Intent.CATEGORY_OPENABLE)},1)}
        folder=button("Importar pasta"){startActivityForResult(Intent(Intent.ACTION_OPEN_DOCUMENT_TREE),2)}
        button("Teste Vulkan (triângulo)"){startActivity(Intent(this,VulkanActivity::class.java))}
        button("Exportar logs"){startActivityForResult(Intent(Intent.ACTION_CREATE_DOCUMENT).apply {type="text/plain";putExtra(Intent.EXTRA_TITLE,"pitaya-log.txt")},3)}
        progress=ProgressBar(this,null,android.R.attr.progressBarStyleHorizontal).apply {isIndeterminate=true;visibility=View.GONE}
        layout.addView(progress)
        status=TextView(this).apply {text="Pronto";setPadding(0,12,0,12)}
        layout.addView(status)
        list=LinearLayout(this).apply {orientation=LinearLayout.VERTICAL}
        layout.addView(ScrollView(this).apply {addView(list)},LinearLayout.LayoutParams(-1,0,1f))
        setContentView(layout);refresh()
    }
    private fun refresh() {
        list.removeAllViews()
        val entries=games.list()
        if(entries.isEmpty())list.addView(TextView(this).apply {text="Nenhum jogo importado"})
        for(game in entries) {
            list.addView(TextView(this).apply {text=game.title;textSize=19f})
            list.addView(Button(this).apply {text="Perfil e controles";isEnabled=!busy;setOnClickListener {GameProfiles.edit(this@MainActivity,game)}})
            list.addView(Button(this).apply {text="Compilar jogo (gerar C++)";isEnabled=!busy;setOnClickListener{
                task("Analisando eboot.bin…") {
                    nativeCompile(File(game.folder,"eboot.bin").absolutePath,File(game.folder,"generated").absolutePath)
                }
            }})
        }
    }
    private fun task(label:String,operation:()->String) {
        if(busy)return
        busy=true;progress.visibility=View.VISIBLE;vpk.isEnabled=false;folder.isEnabled=false;status.text=label;refresh()
        worker.execute {
            val result=try {operation()} catch(e:Exception) {"ERROR: ${e.message}"}
            runOnUiThread {
                if(!isDestroyed) {
                    logs.append(label).append('\n').append(result).append('\n')
                    status.text=result;busy=false;progress.visibility=View.GONE;vpk.isEnabled=true;folder.isEnabled=true;refresh()
                }
            }
        }
    }
    @Deprecated("Activity result API retained for a dependency-light launcher")
    override fun onActivityResult(requestCode:Int,resultCode:Int,data:Intent?) {
        super.onActivityResult(requestCode,resultCode,data)
        if(resultCode!=RESULT_OK)return
        val uri=data?.data?:return
        when(requestCode) {
            1 -> task("Importando VPK…") {
                val title=contentResolver.query(uri,arrayOf(OpenableColumns.DISPLAY_NAME),null,null,null)?.use {if(it.moveToFirst())it.getString(0) else null} ?: "VPK"
                val input=contentResolver.openInputStream(uri)?:error("Não foi possível abrir")
                val game=input.use {games.importVpk(it,title)}
                "Importado: ${game.title}"
            }
            2 -> task("Importando pasta…") {
                val game=games.importTree(uri,"Dump Vita")
                "Importado: ${game.title}"
            }
            3 -> try {contentResolver.openOutputStream(uri)?.use {it.write(logs.toString().toByteArray())};status.text="Logs exportados"}catch(e:Exception){status.text=e.message}
        }
    }
    override fun onDestroy() {worker.shutdown();super.onDestroy()}
}
