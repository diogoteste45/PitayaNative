package com.pitaya.nativeapp

import android.app.Activity
import android.app.AlertDialog
import android.content.Intent
import android.content.res.ColorStateList
import android.graphics.Color
import android.graphics.Typeface
import android.graphics.drawable.GradientDrawable
import android.net.Uri
import android.os.Bundle
import android.os.Build
import android.provider.OpenableColumns
import android.text.Editable
import android.text.TextWatcher
import android.view.Gravity
import android.view.View
import android.widget.*
import java.io.File
import java.util.concurrent.Executors

class MainActivity : Activity() {
    private val bg=Color.rgb(16,21,30)
    private val surface=Color.rgb(26,34,46)
    private val edge=Color.rgb(46,58,73)
    private val ink=Color.rgb(244,246,250)
    private val muted=Color.rgb(158,175,193)
    private val pink=Color.rgb(241,90,145)
    private val mint=Color.rgb(126,221,171)
    private lateinit var games:GameStore
    private lateinit var body:LinearLayout
    private lateinit var list:LinearLayout
    private lateinit var status:TextView
    private lateinit var progress:ProgressBar
    private lateinit var nav:LinearLayout
    private val worker=Executors.newSingleThreadExecutor()
    private var busy=false
    private var page=0
    private var filter=0
    private var query=""
    private var message="Pronto"
    private val logs=StringBuilder()
    private external fun nativeCompile(input:String,output:String):String
    companion object { init { System.loadLibrary("pitaya_android") } }
    private fun dp(n:Int)=(n*resources.displayMetrics.density+0.5f).toInt()
    private fun shape(color:Int,r:Int=16,stroke:Int?=null)=GradientDrawable().apply {
        setColor(color);cornerRadius=dp(r).toFloat();if(stroke!=null)setStroke(dp(1),stroke)
    }
    private fun text(value:String,size:Float=14f,color:Int=ink,bold:Boolean=false)=TextView(this).apply {
        text=value;textSize=size;setTextColor(color);if(bold)setTypeface(typeface,Typeface.BOLD)
    }
    private fun column()=LinearLayout(this).apply {orientation=LinearLayout.VERTICAL}
    private fun row()=LinearLayout(this).apply {orientation=LinearLayout.HORIZONTAL;gravity=Gravity.CENTER_VERTICAL}
    private fun gap(parent:LinearLayout,h:Int=12){parent.addView(View(this),LinearLayout.LayoutParams(1,dp(h)))}
    private fun card()=column().apply {background=shape(surface,18,edge);setPadding(dp(16),dp(14),dp(16),dp(14))}
    private fun action(label:String,primary:Boolean=false,enabled:Boolean=true,run:()->Unit)=TextView(this).apply {
        text=label;textSize=14f;setTypeface(typeface,Typeface.BOLD);gravity=Gravity.CENTER
        setTextColor(if(primary)bg else ink);background=shape(if(primary)pink else surface,12,if(primary)null else edge)
        minHeight=dp(46);setPadding(dp(12),dp(8),dp(12),dp(8));isEnabled=enabled;alpha=if(enabled)1f else .45f
        isClickable=enabled;isFocusable=enabled;setOnClickListener { if(isEnabled)run() }
    }
    private fun pair(parent:LinearLayout,a:View,b:View){
        val r=row();r.addView(a,LinearLayout.LayoutParams(0,-2,1f).apply{marginEnd=dp(8)})
        r.addView(b,LinearLayout.LayoutParams(0,-2,1f));parent.addView(r)
    }
    private fun logo(size:Int)=ImageView(this).apply {setImageResource(R.drawable.pitaya_logo);layoutParams=LinearLayout.LayoutParams(dp(size),dp(size));contentDescription="Pitaya Native"}
    override fun onCreate(savedInstanceState:Bundle?) {
        super.onCreate(savedInstanceState)
        games=GameStore(this)
        page=savedInstanceState?.getInt("page")?:0
        val root=column().apply {setBackgroundColor(bg);setPadding(dp(16),dp(10),dp(16),dp(8))}
        val header=row()
        header.addView(logo(46))
        header.addView(column().apply {
            setPadding(dp(12),0,0,0)
            addView(text("PITAYA NATIVE",21f,ink,true))
            addView(text("PS VITA  /  ANDROID",10f,mint,true))
        },LinearLayout.LayoutParams(0,-2,1f))
        header.addView(text("DEV",11f,pink,true).apply {background=shape(surface,8,edge);setPadding(dp(9),dp(6),dp(9),dp(6))})
        root.addView(header);gap(root,14)
        val scroll=ScrollView(this).apply {isFillViewport=true;isVerticalScrollBarEnabled=false}
        body=column();scroll.addView(body,FrameLayout.LayoutParams(-1,-2))
        root.addView(scroll,LinearLayout.LayoutParams(-1,0,1f))
        progress=ProgressBar(this,null,android.R.attr.progressBarStyleHorizontal).apply {isIndeterminate=true;indeterminateTintList=ColorStateList.valueOf(pink);visibility=View.GONE}
        root.addView(progress)
        status=text(message,12f,muted).apply {setPadding(dp(4),dp(5),dp(4),dp(6));maxLines=4}
        root.addView(status)
        nav=row().apply {background=shape(surface,18,edge);setPadding(dp(4),dp(4),dp(4),dp(4))}
        root.addView(nav);setContentView(root);render()
    }
    override fun onSaveInstanceState(outState:Bundle){outState.putInt("page",page);super.onSaveInstanceState(outState)}
    private fun render(){
        body.removeAllViews();nav.removeAllViews()
        val tabs=listOf("Jogos","Importar","Ajustes")
        for(i in tabs.indices){
            val tab=action(tabs[i],i==page,!busy){page=i;render()}
            nav.addView(tab,LinearLayout.LayoutParams(0,-2,1f).apply{setMargins(dp(2),0,dp(2),0)})
        }
        when(page){0->library();1->importPage();else->settings()}
    }
    private fun library(){
        val all=games.list()
        val ready=all.count {File(it.folder,"generated/guest.cpp").isFile}
        body.addView(card().apply {
            addView(text("SUA BIBLIOTECA",11f,mint,true));gap(this,4)
            addView(text("Play your way.",27f,ink,true));gap(this,5)
            addView(text("${all.size} jogos importados  •  $ready com C++ gerado",13f,muted))
            gap(this,12)
            addView(action("+  Adicionar jogo",true,!busy){page=1;render()})
        })
        gap(body,18)
        body.addView(text("Jogos locais",20f,ink,true));gap(body,8)
        val search=EditText(this).apply {
            setSingleLine(true);hint="Buscar por título";setTextColor(ink);setHintTextColor(muted);textSize=14f
            background=shape(surface,12,edge);setPadding(dp(14),dp(10),dp(14),dp(10));setText(query)
            isEnabled=!busy
        }
        body.addView(search);gap(body,8)
        val tabs=row()
        for((i,label) in listOf("Todos","C++ gerado","Pendentes").withIndex()){
            tabs.addView(action(label,filter==i,!busy){filter=i;render()},LinearLayout.LayoutParams(0,-2,1f).apply{marginEnd=dp(4)})
        }
        body.addView(tabs);gap(body,10)
        list=column();body.addView(list)
        search.addTextChangedListener(object:TextWatcher{
            override fun beforeTextChanged(s:CharSequence?,start:Int,count:Int,after:Int){}
            override fun onTextChanged(s:CharSequence?,start:Int,before:Int,count:Int){query=s?.toString().orEmpty();refreshGames()}
            override fun afterTextChanged(s:Editable?){}
        })
        refreshGames()
    }
    private fun title(game:Game,meta:Map<String,String>)=meta["TITLE"]?.takeIf{it.isNotBlank()}?.take(120)?:game.title
    private fun refreshGames(){
        list.removeAllViews()
        val entries=games.list().map {it to VitaMetadata.read(File(it.folder,"sce_sys/param.sfo"))}
            .filter {(game,meta)->
                val generated=File(game.folder,"generated/guest.cpp").isFile
                (filter==0 || filter==1&&generated || filter==2&&!generated) &&
                    (title(game,meta).contains(query,true) || meta["TITLE_ID"].orEmpty().contains(query,true))
            }
        if(entries.isEmpty()){
            list.addView(card().apply {
                addView(text("Nada por aqui ainda",18f,ink,true));gap(this,5)
                addView(text("Importe um VPK ou uma pasta de jogo do PS Vita. Seus arquivos ficam no dispositivo.",14f,muted))
            });return
        }
        for((game,meta) in entries){
            val generated=File(game.folder,"generated/guest.cpp").isFile
            val c=card();val r=row()
            val art=ImageView(this).apply {
                val bitmap=VitaMetadata.icon(game.folder)
                if(bitmap==null)setImageResource(R.drawable.pitaya_logo) else setImageBitmap(bitmap)
                scaleType=ImageView.ScaleType.CENTER_CROP;background=shape(bg,12);clipToOutline=true
            }
            r.addView(art,LinearLayout.LayoutParams(dp(70),dp(70)))
            r.addView(column().apply {
                setPadding(dp(12),0,0,0);addView(text(title(game,meta),17f,ink,true))
                addView(text(meta["TITLE_ID"]?:"PS Vita • dump local",12f,muted))
                addView(text(if(generated)"C++ GERADO" else "AGUARDANDO PREPARO",10f,if(generated)mint else pink,true))
            },LinearLayout.LayoutParams(0,-2,1f))
            c.addView(r);gap(c,12)
            pair(c,action("Preparar",true,!busy){compile(game)},action("Detalhes",false,!busy){details(game,meta)})
            list.addView(c);gap(list,10)
        }
    }
    private fun details(game:Game,meta:Map<String,String>){
        val content=column().apply {
            setPadding(dp(18),dp(12),dp(18),dp(12))
            addView(text(meta["TITLE_ID"]?:"Dump local",14f,mint,true));gap(this,8)
            addView(text("Versão: "+(meta["APP_VER"]?:"Não informada"),14f))
            addView(text("Execução nativa ainda indisponível. Preparar gera somente C++.",14f,muted));gap(this)
            addView(action("Perfil e controles"){GameProfiles.edit(this@MainActivity,game)});gap(this,8)
            addView(action("Preparar jogo",true){compile(game)})
        }
        val dialog=AlertDialog.Builder(this).setTitle(title(game,meta)).setView(content).setNegativeButton("Fechar",null).create()
        // Dismiss before starting a background task so the progress stays visible.
        content.getChildAt(content.childCount-1).setOnClickListener {dialog.dismiss();compile(game)}
        dialog.show()
    }
    private fun compile(game:Game){
        task("Gerando C++ de ${game.title}…") {
            nativeCompile(File(game.folder,"eboot.bin").absolutePath,File(game.folder,"generated").absolutePath)
        }
    }
    private fun importPage(){
        body.addView(text("Adicionar jogos",25f,ink,true));gap(body,8)
        body.addView(text("Importe seus próprios dumps. Não são necessários PC ou permissões de acesso a todos os arquivos.",14f,muted))
        gap(body)
        body.addView(card().apply {
            addView(text("Arquivo VPK",19f,ink,true));gap(this,5)
            addView(text("Pacote de jogo com eboot.bin na raiz.",13f,muted));gap(this)
            addView(action("Selecionar arquivo",true,!busy){startActivityForResult(Intent(Intent.ACTION_OPEN_DOCUMENT).apply{type="*/*";addCategory(Intent.CATEGORY_OPENABLE)},1)})
        });gap(body)
        body.addView(card().apply{
            addView(text("Pasta de jogo",19f,ink,true));gap(this,5)
            addView(text("Selecione a pasta que contém eboot.bin e sce_sys.",13f,muted));gap(this)
            addView(action("Selecionar pasta",false,!busy){startActivityForResult(Intent(Intent.ACTION_OPEN_DOCUMENT_TREE),2)})
        });gap(body)
        body.addView(text("A preparação aceita ELF ARM descriptografado. SELF e execução de jogos ainda não são suportados.",13f,muted))
    }
    private fun settings(){
        body.addView(text("Configurações",25f,ink,true));gap(body)
        body.addView(card().apply{
            addView(text("Dispositivo",18f,ink,true));gap(this,6)
            addView(text(Build.MANUFACTURER+" "+Build.MODEL,15f))
            addView(text("Android "+Build.VERSION.RELEASE+"  •  "+Build.SUPPORTED_ABIS.firstOrNull().orEmpty(),13f,muted))
            gap(this,10);addView(text("Vulkan do sistema",14f,mint,true))
            addView(text("Carregamento de Turnip personalizado ainda não disponível.",12f,muted));gap(this)
            addView(action("Teste Vulkan (triângulo)",true,!busy){startActivity(Intent(this@MainActivity,VulkanActivity::class.java))})
        });gap(body)
        body.addView(card().apply {
            addView(text("Diagnóstico",18f,ink,true));gap(this,8)
            addView(action("Exportar logs",false,!busy){startActivityForResult(Intent(Intent.ACTION_CREATE_DOCUMENT).apply{type="text/plain";putExtra(Intent.EXTRA_TITLE,"pitaya-log.txt")},3)})
            gap(this,8);addView(action("Ver logs",false,!busy){AlertDialog.Builder(this@MainActivity).setTitle("Logs do launcher").setMessage(logs.toString().ifBlank{"Nenhum registro nesta sessão."}).setPositiveButton("Fechar",null).show()})
        });gap(body)
        body.addView(card().apply {
            addView(text("Pitaya Native",18f,ink,true));addView(text("v0.1.1-dev  •  diogoteste45",13f,muted));gap(this,8)
            addView(text("Recompilação experimental para PS Vita. Interface própria inspirada no fluxo de biblioteca do Peanuts Native.",13f,muted));gap(this)
            addView(action("GitHub do projeto",false,!busy){runCatching{startActivity(Intent(Intent.ACTION_VIEW,Uri.parse("https://github.com/diogoteste45/PitayaNative")))}.onFailure{Toast.makeText(this@MainActivity,"Não foi possível abrir o link",Toast.LENGTH_SHORT).show()}})
        })
    }
    private fun task(label:String,operation:()->String){
        if(busy)return
        busy=true;progress.visibility=View.VISIBLE;status.text=label;render()
        worker.execute {
            val result=try{operation()}catch(e:Exception){"ERROR: ${e.message}"}
            runOnUiThread {
                if(!isDestroyed){
                    logs.append(label).append('\n').append(result).append('\n')
                    message=result;status.text=message;busy=false;progress.visibility=View.GONE
                    if(result.startsWith("Importado:")){page=0;filter=0;query=""}
                    render()
                }
            }
        }
    }
    @Deprecated("Activity result API retained for SAF")
    override fun onActivityResult(requestCode:Int,resultCode:Int,data:Intent?){
        super.onActivityResult(requestCode,resultCode,data)
        if(resultCode!=RESULT_OK)return
        val uri=data?.data?:return
        when(requestCode){
            1->task("Importando VPK…"){
                val title=contentResolver.query(uri,arrayOf(OpenableColumns.DISPLAY_NAME),null,null,null)?.use{if(it.moveToFirst())it.getString(0)else null}?:"VPK"
                val input=contentResolver.openInputStream(uri)?:error("Não foi possível abrir")
                val game=input.use{games.importVpk(it,title)}
                "Importado: ${game.title}"
            }
            2->task("Importando pasta…"){"Importado: ${games.importTree(uri,"Dump Vita").title}"}
            3->try{contentResolver.openOutputStream(uri)?.use{it.write(logs.toString().toByteArray())}?:error("Não foi possível escrever");status.text="Logs exportados"}catch(e:Exception){status.text=e.message}
        }
    }
    override fun onDestroy(){worker.shutdown();super.onDestroy()}
}
