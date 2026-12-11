package com.pitaya.nativeapp

import android.app.Activity
import android.app.AlertDialog
import android.content.Intent
import android.content.res.ColorStateList
import android.graphics.Color
import android.graphics.Canvas
import android.graphics.ColorFilter
import android.graphics.PixelFormat
import android.graphics.drawable.Drawable
import android.graphics.drawable.RippleDrawable
import android.provider.DocumentsContract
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
    private val bg=Color.rgb(27,16,24)
    private val surface=Color.rgb(43,27,39)
    private val edge=Color.rgb(73,46,63)
    private val ink=Color.rgb(244,246,250)
    private val muted=Color.rgb(202,174,190)
    private val pink=Color.rgb(255,103,159)
    private val mint=Color.rgb(126,221,171)
    private lateinit var games:GameStore
    private lateinit var body:LinearLayout
    private lateinit var list:LinearLayout
    private lateinit var status:TextView
    private lateinit var progress:ProgressBar
    private lateinit var shell:FrameLayout
    private lateinit var header:LinearLayout
    private var drawer:View?=null
    private var drawerPanel:View?=null
    private var drawerShade:View?=null
    private var drawerClosing=false
    private var lastScreen=""
    private var lastSetupStep=-2
    private val motion by lazy {PitayaMotion {prefs.getBoolean("motion_enabled",true)}}
    private var setupView:View?=null
    private var step=-1
    private var section=0
    private var showSearch=false
    private val prefs by lazy {getSharedPreferences("pitaya_ui",MODE_PRIVATE)}
    private val sources by lazy {LibrarySources(this,games)}
    private val sections=listOf("Biblioteca","Console","Gráficos","Controles","Telas","Usuários","Aplicativo","Ajuda","Desenvolvedor","Sobre")
    private val symbols=listOf("▦","▣","◈","✥","▭","♙","☷","ⓘ","‹›","✿")
    private fun pattern()=object:Drawable(){
        private val fruit=getDrawable(R.drawable.pitaya_logo)!!.mutate().apply{alpha=24}
        override fun draw(canvas:Canvas){
            canvas.drawColor(bg)
            val spacing=dp(108);val size=dp(30)
            var y= bounds.top+dp(18);var line=0
            while(y<bounds.bottom){
                var x=bounds.left+if(line%2==0)dp(12) else dp(64)
                while(x<bounds.right){
                    canvas.save();canvas.rotate(if((x/spacing+line)%2==0) -22f else 20f,x+size/2f,y+size/2f)
                    fruit.setBounds(x,y,x+size,y+size);fruit.draw(canvas);canvas.restore();x+=spacing
                }
                line++;y+=dp(85)
            }
        }
        override fun setAlpha(alpha:Int){}
        override fun setColorFilter(filter:ColorFilter?){}
        @Deprecated("Legacy drawable API") override fun getOpacity()=PixelFormat.OPAQUE
    }
    private val worker=Executors.newSingleThreadExecutor()
    private var busy=false
    private var page=0
    private var filter=0
    private var query=""
    private var message="Pronto"
    private val logs=StringBuilder()
    external fun nativeCompile(input:String,output:String):String
    external fun nativeLocalBoot(access:SafGameAccess?,input:String,modules:String,appPath:String,savePath:String,titleId:String):String
    private external fun nativeGuestBoot(access:SafGameAccess?,appPath:String,savePath:String,titleId:String):String
    external fun nativeGuestBootProbe(access:SafGameAccess?,savePath:String,titleId:String):String
    private val guestFingerprint by lazy { runCatching {
        assets.open("pitaya-guest.sha256").bufferedReader().use{reader->
            val lines=reader.readText().trim().lines()
            require(lines.size in 1..8 && lines.all{it.matches(Regex("[a-f0-9]{64}"))})
            lines
        }
    }.getOrNull() }
    external fun nativeSafMountProbe(access:SafGameAccess,titleId:String,savePath:String,relative:String):Boolean
    private external fun nativeEngineInit(logPath:String):String
    private external fun nativeHasSdkGuest():Boolean
    external fun nativeDiagnostics(kind:Int):String
    external fun nativeVulkanProbe():String
    external fun nativeWatchdogProbe():Boolean
    private val engineLog by lazy { File(filesDir,"pitaya-engine.log") }
    private fun diagnosticLogs()=runCatching { engineLog.takeIf { it.isFile && it.length()<=1048576 }?.readText().orEmpty() }.getOrDefault("")
    companion object { init { System.loadLibrary("pitaya_engine"); System.loadLibrary("pitaya_android") } }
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
        setTextColor(if(primary)bg else ink);background=RippleDrawable(ColorStateList.valueOf(if(primary)0x33000000 else 0x44FF679F),shape(if(primary)pink else surface,12,if(primary)null else edge),shape(Color.WHITE,12))
        minHeight=dp(46);setPadding(dp(12),dp(8),dp(12),dp(8));isEnabled=enabled;alpha=if(enabled)1f else .45f
        isClickable=enabled;isFocusable=enabled;setOnClickListener { if(isEnabled)run() };motion.press(this)
    }
    private fun pair(parent:LinearLayout,a:View,b:View){
        val r=row();r.addView(a,LinearLayout.LayoutParams(0,-2,1f).apply{marginEnd=dp(8)})
        r.addView(b,LinearLayout.LayoutParams(0,-2,1f));parent.addView(r)
    }
    private fun logo(size:Int)=ImageView(this).apply {setImageResource(R.drawable.pitaya_logo);layoutParams=LinearLayout.LayoutParams(dp(size),dp(size));contentDescription="Pitaya Native"}
    override fun onCreate(savedInstanceState:Bundle?) {
        super.onCreate(savedInstanceState)
        games=GameStore(this)
        logs.append(nativeEngineInit(engineLog.absolutePath)).append('\n')
        page=savedInstanceState?.getInt("page")?:0
        shell=FrameLayout(this).apply {background=pattern()}
        val root=column().apply {setPadding(dp(18),dp(12),dp(18),dp(8))}
        header=row();root.addView(header);gap(root,16)
        val scroll=ScrollView(this).apply {isFillViewport=true;isVerticalScrollBarEnabled=false}
        body=column();scroll.addView(body,FrameLayout.LayoutParams(-1,-2))
        root.addView(scroll,LinearLayout.LayoutParams(-1,0,1f))
        progress=ProgressBar(this,null,android.R.attr.progressBarStyleHorizontal).apply {isIndeterminate=true;indeterminateTintList=ColorStateList.valueOf(pink);visibility=View.GONE}
        root.addView(progress)
        status=text(message,12f,muted).apply {setPadding(dp(4),dp(5),dp(4),dp(6));maxLines=4;visibility=View.GONE}
        root.addView(status)
        shell.addView(root,FrameLayout.LayoutParams(-1,-1));setContentView(shell);render()
        val firmwareRequired = org.vita3k.emulator.NativeLib.available &&
            (prefs.getInt("vita_firmware_mask", 0) and 6) != 6
        if (firmwareRequired) {
            step = 1
            showSetup()
        } else if (!prefs.getBoolean("setup_done", false) && games.list().isEmpty()) {
            step = savedInstanceState?.getInt("step", -1) ?: -1
            showSetup()
        }
    }
    override fun onSaveInstanceState(outState:Bundle){outState.putInt("page",page);outState.putInt("step",step);super.onSaveInstanceState(outState)}
    private fun render(){
        val screen="$page:$section"
        val changed=screen!=lastScreen
        lastScreen=screen
        body.removeAllViews();header.removeAllViews()
        if(page==0){
            header.addView(logo(44))
            header.addView(column().apply {
                setPadding(dp(10),0,0,0)
                addView(text("Pitaya Native",23f,ink,true))
                addView(text("pitaya-native-"+BuildConfig.VERSION_NAME,11f,pink,true))
            },LinearLayout.LayoutParams(0,-2,1f))
            header.addView(action("?",false,!busy){page=2;section=7;render()}.apply{contentDescription="Ajuda"},LinearLayout.LayoutParams(dp(44),dp(46)))
            header.addView(action("⚙",false,!busy){page=2;section=0;render()}.apply{contentDescription="Configurações"},LinearLayout.LayoutParams(dp(48),dp(46)).apply{marginStart=dp(6)})
            library()
        }else{
            header.addView(action("☰",false,!busy){openDrawer()}.apply{contentDescription="Menu lateral"},LinearLayout.LayoutParams(dp(46),dp(46)))
            header.addView(column().apply{
                setPadding(dp(12),0,0,0);addView(text(if(page==1)"Importar" else sections[section],24f,ink,true));addView(text("Configurações",13f,muted))
            },LinearLayout.LayoutParams(0,-2,1f))
            header.addView(action("⌂",false,!busy){page=0;render()}.apply{contentDescription="Voltar à biblioteca"},LinearLayout.LayoutParams(dp(46),dp(46)))
            if(page==1)importPage() else sectionPage()
        }
        if(changed){motion.enter(header,0f,dp(8).toFloat(),170);motion.enter(body,0f,dp(14).toFloat(),230)}
    }
    private fun library(){
        val all=games.list()
        if(all.isEmpty()){
            body.addView(text("Nenhum jogo encontrado. Adicione uma pasta com arquivos VPK ou dumps do PS Vita em Configurações › Biblioteca.",15f,muted));gap(body,16)
            body.addView(action("+  Adicionar jogos",true,!busy){page=2;section=0;render()});return
        }
        val r=row()
        r.addView(text("${all.size} jogos",16f,muted,true),LinearLayout.LayoutParams(0,-2,1f))
        r.addView(action("⌕",false,!busy){showSearch=!showSearch;query="";render()})
        r.addView(action("+",true,!busy){page=1;render()})
        body.addView(r);gap(body,10)
        if(showSearch){
            val search=EditText(this).apply {
                setSingleLine(true);hint="Buscar por título";setTextColor(ink);setHintTextColor(muted);textSize=14f
                background=shape(surface,12,edge);setPadding(dp(14),dp(10),dp(14),dp(10));setText(query);isEnabled=!busy
            }
            body.addView(search);gap(body,8)
            search.addTextChangedListener(object:TextWatcher{
                override fun beforeTextChanged(s:CharSequence?,start:Int,count:Int,after:Int){}
                override fun onTextChanged(s:CharSequence?,start:Int,before:Int,count:Int){query=s?.toString().orEmpty();refreshGames()}
                override fun afterTextChanged(s:Editable?){}
            })
        }
        val tabs=row()
        for((i,label) in listOf("Todos","Analisados","Pendentes").withIndex()){
            tabs.addView(action(label,filter==i,!busy){filter=i;render()},LinearLayout.LayoutParams(0,-2,1f).apply{marginEnd=dp(4)})
        }
        body.addView(tabs);gap(body,10);list=column();body.addView(list);refreshGames()
    }
    private fun closeDrawer(){
        val overlay=drawer?:return
        if(drawerClosing)return
        drawerClosing=true
        val finish={
            if(drawer===overlay){shell.removeView(overlay);drawer=null;drawerPanel=null;drawerShade=null;drawerClosing=false}
        }
        val panel=drawerPanel
        if(panel==null||!motion.enabled()){finish();return}
        overlay.isClickable=false
        drawerShade?.animate()?.cancel()
        drawerShade?.animate()?.alpha(0f)?.setDuration(170)?.start()
        panel.animate().cancel()
        panel.animate().translationX(-panel.layoutParams.width.toFloat()).setInterpolator(PitayaMotion.exitCurve).setDuration(210).withEndAction{finish()}.start()
    }
    private fun openDrawer(){
        if(drawer!=null)return
        val overlay=FrameLayout(this).apply{isClickable=true}
        val shade=View(this).apply{setBackgroundColor(0x99000000.toInt());setOnClickListener{closeDrawer()}}
        overlay.addView(shade,FrameLayout.LayoutParams(-1,-1))
        val panel=column().apply{background=shape(surface,24,edge);setPadding(dp(12),dp(18),dp(12),dp(14));isClickable=true}
        val title=row();title.addView(logo(44))
        title.addView(column().apply{setPadding(dp(10),0,0,0);addView(text("Configurações",20f,ink,true));addView(text("pitaya-native-"+BuildConfig.VERSION_NAME,11f,muted))},LinearLayout.LayoutParams(0,-2,1f))
        title.addView(action("×"){closeDrawer()},LinearLayout.LayoutParams(dp(44),dp(44)));panel.addView(title);gap(panel,16)
        val links=column()
        sections.forEachIndexed {i,name->
            val selected=page==2&&section==i
            links.addView(TextView(this).apply {
                text=symbols[i]+"    "+name;textSize=17f;setTypeface(typeface,Typeface.BOLD)
                setTextColor(if(selected)bg else ink);gravity=Gravity.CENTER_VERTICAL
                background=shape(if(selected)pink else Color.TRANSPARENT,14)
                setPadding(dp(16),0,dp(12),0);minHeight=dp(52)
                setOnClickListener{if(!drawerClosing){page=2;section=i;closeDrawer();render()}};motion.press(this)
            });gap(links,3)
        }
        panel.addView(ScrollView(this).apply{addView(links)},LinearLayout.LayoutParams(-1,0,1f))
        panel.addView(action("←  Voltar aos jogos"){closeDrawer();page=0;render()})
        overlay.addView(panel,FrameLayout.LayoutParams((resources.displayMetrics.widthPixels*.76f).toInt().coerceAtMost(dp(360)),-1,Gravity.START))
        shell.addView(overlay,FrameLayout.LayoutParams(-1,-1));drawer=overlay;drawerPanel=panel;drawerShade=shade
        if(motion.enabled()){
            shade.alpha=0f;shade.animate().alpha(1f).setDuration(220).start()
            motion.enter(panel,-panel.layoutParams.width.toFloat(),0f,280,fade=false)
        }
    }
    private fun pickLibrary(){startActivityForResult(Intent(Intent.ACTION_OPEN_DOCUMENT_TREE).apply{addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION or Intent.FLAG_GRANT_PERSISTABLE_URI_PERMISSION)},4)}
    private fun showSetup(){
        val direction=if(step>=lastSetupStep)1f else -1f
        val changed=step!=lastSetupStep||setupView==null
        lastSetupStep=step
        setupView?.let{shell.removeView(it)}
        val outer=column().apply{background=pattern();setPadding(dp(20),dp(16),dp(20),dp(16))}
        val inner=column()
        val hero=logo(144);val hp=LinearLayout.LayoutParams(dp(144),dp(144)).apply{gravity=Gravity.CENTER_HORIZONTAL;topMargin=dp(24);bottomMargin=dp(24)}
        hero.background=shape(surface,90);hero.setPadding(dp(14),dp(14),dp(14),dp(14));inner.addView(hero,hp)
        if(step>=0){
            val line=row();line.addView(action("←",false,!busy){step--;showSetup()});line.addView(text("  ETAPA ${step+1} DE 4",13f,muted,true));inner.addView(line);gap(inner)
            val dots=row()
            repeat(4){i->dots.addView(View(this).apply{background=shape(if(i<=step)pink else edge,4)},LinearLayout.LayoutParams(0,dp(4),1f).apply{marginEnd=dp(5)})}
            inner.addView(dots);gap(inner,18)
        }else{inner.addView(text("BEM-VINDO",14f,mint,true));gap(inner,8)}
        val titles=listOf("Acesso aos arquivos","Firmware do PS Vita","Teste de gráficos","Onde estão seus jogos?")
        val descriptions=listOf(
            "O Android permite selecionar arquivos e pastas específicas. Seus dados ficam no aparelho; não é necessário liberar acesso a todo o armazenamento.",
            "Para continuar, instale o firmware do PS Vita e o pacote de fontes. Selecione um arquivo .PUP por vez.",
            "O Pitaya usa Vulkan para o diagnóstico gráfico. Você pode testar o triângulo antes de continuar. O suporte a drivers Turnip personalizados ainda está em desenvolvimento.",
            "Adicione as pastas com VPK ou dumps do PS Vita. O Pitaya pode procurar jogos nelas novamente pelo menu Biblioteca."
        )
        inner.addView(text(if(step<0)"Pitaya Native" else titles[step],30f,ink,true));gap(inner,12)
        inner.addView(text(if(step<0)"Seus jogos do PS Vita, preparados para este dispositivo. Configure arquivos, entrada, gráficos e biblioteca em quatro etapas." else descriptions[step],16f,muted))
        val engineAvailable = step == 1 && org.vita3k.emulator.NativeLib.available
        val firmwareMask = prefs.getInt("vita_firmware_mask", 0)
        val firmwareReady = (firmwareMask and 6) == 6
        if (step == 1) {
            gap(inner)
            if (engineAvailable) {
                inner.addView(text(if ((firmwareMask and 2) != 0) "Firmware instalado" else "Firmware pendente", 15f, ink))
                inner.addView(text(if ((firmwareMask and 4) != 0) "Fontes instaladas" else "Fontes pendentes", 15f, ink))
                gap(inner)
                inner.addView(action("Selecionar arquivo .PUP", false, !busy) {
                    startActivityForResult(Intent(Intent.ACTION_OPEN_DOCUMENT).apply {
                        addCategory(Intent.CATEGORY_OPENABLE)
                        type = "*/*"
                    }, 6)
                })
            } else {
                inner.addView(text("Motor Vita indisponível nesta compilação.", 15f, muted))
            }
        }
        if(step==3){gap(inner);inner.addView(action("+  Adicionar pasta",false,!busy){pickLibrary()});gap(inner,8);inner.addView(text(sources.labels().ifEmpty{listOf("Nenhuma pasta selecionada")}.joinToString("\n"),13f,muted))}
        if(step==2){gap(inner);inner.addView(action("Testar Vulkan"){startActivity(Intent(this,VulkanActivity::class.java))})}
        outer.addView(ScrollView(this).apply{addView(inner);isFillViewport=true},LinearLayout.LayoutParams(-1,0,1f))
        if(busy)outer.addView(ProgressBar(this,null,android.R.attr.progressBarStyleHorizontal).apply{isIndeterminate=true;indeterminateTintList=ColorStateList.valueOf(pink)})
        if((step==1||step==3)&&message!="Pronto")outer.addView(text(message,12f,muted))
        gap(outer,8)
        outer.addView(action(if(step<0)"Configurar" else if(step==3)"Concluir" else "Continuar",true,!busy && (!engineAvailable || firmwareReady)){
            if(step==3){prefs.edit().putBoolean("setup_done",true).apply();setupView?.let{shell.removeView(it)};setupView=null;page=0;render()}
            else{step++;showSetup()}
        })
        gap(outer,8);outer.addView(text("Arquivos e pastas permanecem neste dispositivo.",12f,muted).apply{gravity=Gravity.CENTER})
        shell.addView(outer,FrameLayout.LayoutParams(-1,-1));setupView=outer
        if(changed){motion.enter(inner,direction*dp(20),0f,260);motion.hero(hero)}
    }
    private fun group(label:String,build:LinearLayout.()->Unit){body.addView(text(label,12f,muted,true));gap(body,6);body.addView(card().apply(build));gap(body,18)}
    private fun LinearLayout.option(title:String,description:String,run:(()->Unit)?=null){
        val r=row()
        r.addView(column().apply{addView(text(title,17f,ink,true));gap(this,3);addView(text(description,13f,muted))},LinearLayout.LayoutParams(0,-2,1f))
        if(run!=null)r.addView(text("›",24f,pink,true))
        r.setPadding(dp(5),dp(9),dp(5),dp(9));if(run!=null){r.isEnabled=!busy;r.background=RippleDrawable(ColorStateList.valueOf(0x44FF679F),null,shape(Color.WHITE,12));r.setOnClickListener{if(!busy)run()};motion.press(r)}
        addView(r)
    }
    private fun sectionPage(){
        when(section){
            0->{
                body.addView(text("Onde o aplicativo encontra seus jogos, o espaço utilizado e a preparação.",15f,muted));gap(body,16)
                group("PASTAS"){
                    option("Pasta de jogos",sources.labels().joinToString("\n").ifEmpty{"Nenhuma pasta selecionada"}){pickLibrary()}
                    option("Adicionar pasta","VPKs e dumps locais"){pickLibrary()}
                    option("Pastas","Gerenciar locais autorizados"){manageSources()}
                    option("Reexaminar","Procurar novos jogos nas pastas"){scanSources()}
                    option("Importar arquivo","Selecionar ZIP/VPK/7z individual"){page=1;render()}
                }
                group("COMPILAÇÕES"){
                    option("Preparação local","Análise estática local; build ARM64 via CI privado.")
                    option("Agendamento","Compilar carregando ou durante a noite ainda não implementado.")
                }
                group("ARMAZENAMENTO"){
                    val stat=android.os.StatFs(filesDir.path)
                    option("Espaço disponível",android.text.format.Formatter.formatFileSize(this@MainActivity,stat.availableBytes))
                    option("Jogos importados","${games.list().size} jogos na biblioteca privada.")
                }
            }
            1->group("PS VITA"){option("Arquitetura","ARMv7 / Thumb-2 → C++ → ARM64 (incompleto)");option("Instalar firmware ou fontes", "Selecione o arquivo .PUP na memória do aparelho.") {
                if (org.vita3k.emulator.NativeLib.available) {
                    startActivityForResult(Intent(Intent.ACTION_OPEN_DOCUMENT).apply {
                        addCategory(Intent.CATEGORY_OPENABLE)
                        type = "*/*"
                    }, 6)
                } else {
                    AlertDialog.Builder(this@MainActivity)
                        .setMessage("O motor Vita ainda não está disponível nesta compilação.")
                        .setPositiveButton("Fechar", null).show()
                }
            };option("Runtime","HLE em desenvolvimento; jogos ainda não executam.")}
            2->group("VULKAN"){
                option("Driver gráfico",if(prefs.getBoolean("custom_driver",false)) "Driver personalizado selecionado; fallback para sistema" else "Vulkan do sistema"){chooseDriver()}
                option("Teste Vulkan","Renderizar o triângulo de diagnóstico"){startActivity(Intent(this@MainActivity,VulkanActivity::class.java))}
                option("Upscaling do motor Vita", "Escolha bilinear ou AMD FSR no Vulkan.") {
                    AlertDialog.Builder(this@MainActivity)
                        .setTitle("Upscaling")
                        .setItems(arrayOf("Bilinear", "AMD FSR")) { _, index ->
                            task("Salvando filtro gráfico…") {
                                val engine = org.vita3k.emulator.NativeLib
                                check(engine.available) { "Motor Vita indisponível." }
                                if (!engine.isInitialized()) {
                                    val storage = File(filesDir, "vita-runtime").apply { mkdirs() }
                                    check(engine.init(storage.absolutePath)) { "Falha ao iniciar o motor Vita." }
                                }
                                check(engine.setPitayaUpscaling(index == 1)) {
                                    "Filtro indisponível na configuração atual."
                                }
                                if (index == 1) "Preferência AMD FSR salva." else "Preferência bilinear salva."
                            }
                        }.setNegativeButton("Cancelar", null).show()
                }
                option("Perfil gráfico por jogo","Resolução e controles do Pitaya"){chooseProfile()}
            }
            3->group("CONTROLES"){option("Layout por jogo","Arraste e salve as posições na prévia."){chooseProfile()};option("Entrada","Integração com jogo ainda pendente.")}
            4->group("TELAS"){option("Resolução por jogo","Preferências 360p, 480p ou 960 × 544"){chooseProfile()};option("Modo de exibição","Diagnóstico Vulkan em paisagem.")}
            5->group("PERFIL"){option("Usuário local","A biblioteca é armazenada no perfil Android atual.");option("Múltiplos usuários","Não implementado no aplicativo.")}
            6->group("APLICATIVO"){addView(Switch(this@MainActivity).apply {text="Animações da interface";setTextColor(ink);isChecked=prefs.getBoolean("motion_enabled",true);minHeight=dp(52);setOnCheckedChangeListener{_,checked->prefs.edit().putBoolean("motion_enabled",checked).apply()}});option("Configuração inicial","Reabrir o assistente de boas-vindas"){step=-1;showSetup()};option("Dispositivo",Build.MANUFACTURER+" "+Build.MODEL+" • Android "+Build.VERSION.RELEASE)}
            7->group("AJUDA"){option("Como adicionar jogos","Selecione um VPK ou pasta com eboot.bin e sce_sys."){page=2;section=0;render()};option("Por que não abre jogos?","O recompilador e o runtime ainda são experimentais.");option("Diagnóstico","Teste Vulkan e exportação de logs"){page=2;section=8;render()}}
            8->group("DESENVOLVEDOR"){
                option("Teste Vulkan","Abrir diagnóstico"){startActivity(Intent(this@MainActivity,VulkanActivity::class.java))}
          option("Teste watchdog","Guest sintético em processo separado"){task("Testando watchdog…"){if(GuestProbeClient.run(this@MainActivity,false).outcome=="finished")"Watchdog e TLS: teste passou. Exporte o diagnóstico." else "ERROR: teste watchdog falhou"}}
          option("Teste isolamento","Encerra somente o processo de diagnóstico sintético"){task("Testando isolamento…"){if(GuestProbeClient.run(this@MainActivity,true).outcome=="process_died")"Processo guest encerrado; launcher preservado. Exporte o diagnóstico." else "ERROR: isolamento não confirmado"}}
                if(nativeHasSdkGuest()){
                    option("Jogar homebrew de teste","Triângulo GXM original"){startActivity(Intent(this@MainActivity,VulkanActivity::class.java).putExtra("sdkGxm",true))}
                    option("Teste quad GXM","Textura do guest e comparação dos pixels da GPU"){startActivity(Intent(this@MainActivity,VulkanActivity::class.java).putExtra("sdkTextured",true))}
                    option("Teste controle e toque","Vermelho neutro, verde botão A, azul toque"){startActivity(Intent(this@MainActivity,VulkanActivity::class.java).putExtra("sdkInput",true))}
                    option("Teste cubo girando","12 matrizes do homebrew; comparação de pixels Vulkan"){startActivity(Intent(this@MainActivity,VulkanActivity::class.java).putExtra("sdkRotation",true))}
                    option("Teste cubo GXM","Cubo estático com profundidade e leitura dos pixels"){startActivity(Intent(this@MainActivity,VulkanActivity::class.java).putExtra("sdkCube",true))}
                    option("Teste FSR 1.0","EASU + RCAS no framebuffer original, comparação de referência"){startActivity(Intent(this@MainActivity,VulkanActivity::class.java).putExtra("sdkFsr",true))}
                    option("Teste FSR GXM","Render offscreen do quad, EASU + RCAS e apresentação"){startActivity(Intent(this@MainActivity,VulkanActivity::class.java).putExtra("sdkFsrGxm",true))}
                    option("Teste áudio SDK","PCM original via AAudio; consultar log"){startActivity(Intent(this@MainActivity,VulkanActivity::class.java).putExtra("sdkAudio",true))}
                }
                option("Exportar diagnóstico ZIP","Motor, NIDs, instruções e GPU Vulkan"){startActivityForResult(Intent(Intent.ACTION_CREATE_DOCUMENT).apply{type="application/zip";addCategory(Intent.CATEGORY_OPENABLE);putExtra(Intent.EXTRA_TITLE,"pitaya-diagnostico.zip")},3)}
                option("Ver logs","Registros da sessão"){AlertDialog.Builder(this@MainActivity).setTitle("Logs").setMessage(diagnosticLogs().ifBlank{"Nenhum registro"}).setPositiveButton("Fechar",null).show()}
            }
            9->group("PITAYA NATIVE"){option("Versão",BuildConfig.VERSION_NAME+" • "+BuildConfig.ENGINE_COMMIT.take(8)+" • diogoteste45");option("GitHub","Código-fonte do projeto"){runCatching{startActivity(Intent(Intent.ACTION_VIEW,Uri.parse("https://github.com/diogoteste45/PitayaNative")))} };option("Créditos","Interface própria inspirada no Peanuts Native.")}
        }
    }
    private fun chooseDriver(){
        AlertDialog.Builder(this).setTitle("Driver Vulkan").setMessage("Um driver .so é código nativo executável. Selecione apenas um arquivo de origem confiável e compatível com seu Android. Nem todo Turnip funciona fora do loader do sistema.")
            .setPositiveButton("Selecionar .so"){_,_->startActivityForResult(Intent(Intent.ACTION_OPEN_DOCUMENT).apply{type="*/*";addCategory(Intent.CATEGORY_OPENABLE)},5)}
            .setNeutralButton("Usar sistema"){_,_->prefs.edit().putBoolean("custom_driver",false).apply();render()}
            .setNegativeButton("Cancelar",null).show()
    }
    private fun chooseProfile(){
        val items=games.list();if(items.isEmpty()){Toast.makeText(this,"Importe um jogo primeiro",Toast.LENGTH_SHORT).show();return}
        AlertDialog.Builder(this).setTitle("Escolher jogo").setItems(items.map{it.title}.toTypedArray()){_,i->GameProfiles.edit(this,items[i])}.show()
    }
    private fun manageSources(){
        val items=sources.entries()
        if(items.isEmpty()){Toast.makeText(this,"Nenhuma pasta cadastrada",Toast.LENGTH_SHORT).show();return}
        AlertDialog.Builder(this).setTitle("Remover acesso à pasta").setItems(sources.labels().toTypedArray()){_,i->
            AlertDialog.Builder(this).setMessage("Remover esta pasta da busca? Jogos já importados serão mantidos.").setNegativeButton("Cancelar",null).setPositiveButton("Remover"){_,_->sources.remove(items[i]);render()}.show()
        }.show()
    }
    private fun scanSources(){
        task("Procurando jogos…"){
            val result=sources.scan()
            games.list().filter{!File(it.folder,".pitaya-analysis-status").isFile}.forEach{analyze(it)}
            result
        }
    }
    @Deprecated("Legacy back handling")
    override fun onBackPressed(){
        if(drawer!=null){closeDrawer();return}
        if(setupView!=null){if(step>=0&&!busy){step--;showSetup()};return}
        if(page!=0){page=0;render();return}
        super.onBackPressed()
    }
    private fun title(game:Game,meta:Map<String,String>)=meta["TITLE"]?.takeIf{it.isNotBlank()}?.take(120)?:game.title
    private fun refreshGames(){
        list.removeAllViews()
        val entries=games.list().map {it to games.metadata(it)}
            .filter {(game,meta)->
                val generated=games.state(game)=="ANALISADO"
                (filter==0 || filter==1&&generated || filter==2&&!generated) &&
                    (title(game,meta).contains(query,true) || meta["TITLE_ID"].orEmpty().contains(query,true))
            }
        if(entries.isEmpty()){
            list.addView(card().apply {
                addView(text("Nada por aqui ainda",18f,ink,true));gap(this,5)
                addView(text("Importe um VPK ou uma pasta de jogo do PS Vita. Seus arquivos ficam no dispositivo.",14f,muted))
            });return
        }
        for((index,entry) in entries.withIndex()){
            val (game,meta)=entry
            val generated=games.state(game)=="ANALISADO"
            val c=card();val r=row()
            val art=ImageView(this).apply {
                setImageResource(R.drawable.pitaya_logo)
                contentDescription="Ícone de "+title(game,meta)
                scaleType=ImageView.ScaleType.CENTER_CROP;background=shape(bg,12);clipToOutline=true
            }
            r.addView(art,LinearLayout.LayoutParams(dp(70),dp(70)))
            if(!worker.isShutdown)worker.execute{
                val bitmap=games.icon(game)
                if(bitmap!=null)runOnUiThread{if(!isDestroyed&&art.isAttachedToWindow)art.setImageBitmap(bitmap)}
            }
            r.addView(column().apply {
                setPadding(dp(12),0,0,0);addView(text(title(game,meta),17f,ink,true))
                addView(text(meta["TITLE_ID"]?:"PS Vita • dump local",12f,muted))
                addView(text(games.state(game),10f,if(generated)mint else pink,true))
                runCatching{File(game.folder,".pitaya-analysis-status").takeIf{it.isFile&&it.length()<=4096}?.readText()?.take(2048)}.getOrNull()?.let{addView(text(it,11f,muted))}
            },LinearLayout.LayoutParams(0,-2,1f))
            c.addView(r);gap(c,12)
            pair(c,action("Jogar",true,!busy){boot(game)},action("Detalhes",false,!busy){details(game,meta)})
            list.addView(c);gap(list,10)
            if(!showSearch && index<6)motion.enter(c,0f,dp(10).toFloat(),200,delay=index*25L)
        }
    }
    private fun details(game:Game,meta:Map<String,String>){
        val content=column().apply {
            setPadding(dp(18),dp(12),dp(18),dp(12))
            addView(text(meta["TITLE_ID"]?:"Dump local",14f,mint,true));gap(this,8)
            addView(text("Versão: "+(meta["APP_VER"]?:"Não informada"),14f))
            addView(text("Estado: "+games.state(game)+" • Compilado: não • Jogável: não",14f,muted));gap(this,5)
            addView(text(if(guestFingerprint!=null)"APK com biblioteca AOT: inicialização experimental, não é jogabilidade validada." else "Runtime local ARM/Thumb experimental; ainda sem jogabilidade confirmada.",14f,muted));gap(this)
            addView(action("Perfil e controles"){GameProfiles.edit(this@MainActivity,game)});gap(this,8)
            addView(text("Executável: "+runCatching{games.selectedExecutable(game)}.getOrDefault("seleção inválida"),13f,muted));gap(this,5)
            addView(action("Escolher executável local"){chooseExecutable(game)});gap(this,8)
            if(game.tree!=null&&meta["TITLE_ID"]?.matches(Regex("[A-Za-z0-9]{9}"))==true){
                addView(action("Testar leitura SAF"){task("Testando leitura somente leitura…"){
                    val access=SafGameAccess(this@MainActivity,game.tree,game.documentId!!)
                    if(nativeSafMountProbe(access,meta.getValue("TITLE_ID"),games.saveRoot(game).absolutePath,"EBOOT.BIN"))"Mapeamento app0:/ e ux0:/app validado." else "ERROR: leitura SAF não confirmada"
                }});gap(this,8)
            }
            addView(action("Relatório de compatibilidade",true){compile(game)})
        }
        val dialog=AlertDialog.Builder(this).setTitle(title(game,meta)).setView(content).setNegativeButton("Fechar",null).create()
        // Dismiss before starting a background task so the progress stays visible.
        content.getChildAt(content.childCount-1).setOnClickListener {dialog.dismiss();compile(game)}
        if(motion.enabled())dialog.window?.setWindowAnimations(R.style.PitayaDialogMotion)
        dialog.show()
    }
    private fun chooseExecutable(game:Game){
        val input=android.widget.EditText(this).apply{
            setSingleLine(true)
            inputType=android.text.InputType.TYPE_CLASS_TEXT or android.text.InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS
            setText(runCatching{games.selectedExecutable(game)}.getOrDefault("eboot.bin"))
            hint="pasta/arquivo.bin"
        }
        AlertDialog.Builder(this).setTitle("Executável local")
            .setMessage("Caminho relativo à pasta do jogo. Use somente arquivos ELF/SELF já legíveis; os arquivos originais não serão alterados.")
            .setView(input).setNegativeButton("Cancelar",null)
            .setNeutralButton("Restaurar padrão"){_,_->task("Selecionando executável…"){games.selectExecutable(game,"eboot.bin");"Executável padrão selecionado. Abra o jogo novamente."}}
            .setPositiveButton("Selecionar"){_,_->val path=input.text.toString();task("Selecionando executável…"){games.selectExecutable(game,path);"Executável local selecionado. Abra o jogo novamente."}}.show()
    }
    private fun boot(game:Game){
        val storage = File(filesDir, "vita-runtime")
        if (game.folder.parentFile == File(storage, "vita/ux0/app")) {
            task("Iniciando jogo…") {
                val engine = org.vita3k.emulator.NativeLib
                check(engine.available && (engine.isInitialized() || engine.init(storage.absolutePath))) {
                    "Motor Vita indisponível."
                }
                check((engine.getFirmwareInstallStateMask() and 6) == 6) {
                    "Instale o firmware e as fontes na tela PS Vita."
                }
                val titleId = game.folder.name
                require(titleId.matches(Regex("[A-Za-z0-9]{9}"))) { "Identificador de jogo inválido." }
                runOnUiThread {
                    if (!isDestroyed && !isFinishing) {
                        val launch = Intent().setClassName(this, "${packageName}.PitayaGameActivity")
                            .putExtra("title_id", titleId)
                        startActivity(launch)
                    }
                }
                "Abrindo ${game.title}…"
            }
            return
        }
        task("Inicializando guest ARM64…"){
            val expected=guestFingerprint
            val title=games.metadata(game)["TITLE_ID"]?.takeIf{it.matches(Regex("[A-Za-z0-9]{9}"))} ?: error("TITLE_ID inválido")
            val save=games.saveRoot(game)
            val access=game.tree?.let{SafGameAccess(this,it,game.documentId!!)}
            val app=if(access==null)game.folder.absolutePath else save.absolutePath
            if(expected==null){
                val result=games.withAnalysisInput(game){input,modules,_->nativeLocalBoot(access,input.absolutePath,modules.absolutePath,app,save.absolutePath,title)}
                File(game.folder,".pitaya-analysis-status").writeText(result.take(2048))
                return@task result
            }
            val actual=games.withAnalysisInput(game){input,modules,_->
                fun hash(file:File):String{
                    val digest=java.security.MessageDigest.getInstance("SHA-256")
                    file.inputStream().use{stream->
                        val bytes=ByteArray(65536)
                        while(true){val n=stream.read(bytes);if(n<0)break;digest.update(bytes,0,n)}
                    }
                    return digest.digest().joinToString(""){(it.toInt() and 255).toString(16).padStart(2,'0')}
                }
                listOf(hash(input))+modules.listFiles().orEmpty().filter{it.isFile}.map{hash(it)}.sorted()
            }
            require(actual==expected){"Este APK foi compilado para outro executável ou conjunto de módulos"}
            nativeGuestBoot(access,app,save.absolutePath,title)
        }
    }
    private fun analyze(game:Game):String {
        File(filesDir,"compatibility.txt").delete()
        File(game.folder,".analysis-ok").delete()
        val result=try {
            games.withAnalysisInput(game){input,modules,pfs->
                games.updateExecutableState(game,games.knownHeader(input.inputStream()))
                val result=nativeCompile(input.absolutePath,modules.absolutePath)
                if(result.startsWith("Relatório de compatibilidade pronto"))File(game.folder,".analysis-ok").writeText("ok")
                if(pfs)result+" • sce_pfs presente: arquivos legíveis necessários." else result
            }
        }catch(e:Exception){
            File(filesDir,"compatibility.txt").writeText("pitaya-compat-v1\nloader=failed\nreason=local_input_unavailable\ncfg_status=unavailable\nimport_status=unavailable\ngxp_status=unavailable\n")
            "ERROR: não foi possível ler os arquivos para análise."
        }
        File(game.folder,".pitaya-analysis-status").writeText(result.take(2048))
        return result
    }
    private fun compile(game:Game){task("Analisando compatibilidade…"){analyze(game)}}
    private fun importPage(){
        body.addView(text("Adicionar jogos",25f,ink,true));gap(body,8)
        body.addView(text("Importe seus próprios dumps. Não são necessários PC ou permissões de acesso a todos os arquivos.",14f,muted))
        gap(body)
        body.addView(card().apply {
            addView(text("Arquivo ZIP/VPK/7z",19f,ink,true));gap(this,5)
            addView(text("Pacote de jogo com eboot.bin na raiz ou em app/TITLEID.",13f,muted));gap(this)
            addView(action("Selecionar arquivo",true,!busy){startActivityForResult(Intent(Intent.ACTION_OPEN_DOCUMENT).apply{type="*/*";addCategory(Intent.CATEGORY_OPENABLE)},1)})
        });gap(body)
        body.addView(card().apply{
            addView(text("Pasta de jogo",19f,ink,true));gap(this,5)
            addView(text("Selecione a pasta do jogo ou a pasta pai (app/TITLEID).",13f,muted));gap(this)
            addView(action("Selecionar pasta",false,!busy){startActivityForResult(Intent(Intent.ACTION_OPEN_DOCUMENT_TREE).apply{addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION or Intent.FLAG_GRANT_PERSISTABLE_URI_PERMISSION)},2)})
        });gap(body)
        body.addView(text("A pasta permanece no local original. ELF/SELF plaintext podem ser analisados; jogo compilado e jogável ainda não são suportados.",13f,muted))
    }
    private fun task(label:String,operation:()->String){
        if(busy)return
        busy=true;progress.visibility=View.VISIBLE;status.visibility=View.VISIBLE;status.text=label;render();if(setupView!=null)showSetup()
        worker.execute {
            val result=try{operation()}catch(e:Exception){"ERROR: ${e.message}"}
            runOnUiThread {
                if(!isDestroyed){
                    logs.append(label).append('\n').append(result).append('\n')
                    message=result;status.text=message;busy=false;progress.visibility=View.GONE
                    if(result.startsWith("Importado:")){page=0;filter=0;query=""}
                    render();if(setupView!=null)showSetup()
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
            1->task("Importando pacote…"){
                val title=contentResolver.query(uri,arrayOf(OpenableColumns.DISPLAY_NAME),null,null,null)?.use{if(it.moveToFirst())it.getString(0)else null}?:"VPK"
                val input=contentResolver.openInputStream(uri)?:error("Não foi possível abrir")
                val extension = title.substringAfterLast('.', "").lowercase(java.util.Locale.ROOT)
                val engine = org.vita3k.emulator.NativeLib
                if (extension in setOf("zip", "vpk") && engine.available) {
                    input.use { source ->
                        val storage = File(filesDir, "vita-runtime").apply { mkdirs() }
                        if (!engine.isInitialized()) {
                            check(engine.init(storage.absolutePath)) { "Falha ao iniciar o motor Vita." }
                        }
                        val staged = File.createTempFile("vita-import-", ".$extension", cacheDir)
                        try {
                            staged.outputStream().use { target -> source.copyTo(target) }
                            val installed = engine.installArchive(staged.absolutePath,
                                object : org.vita3k.emulator.data.InstallCallback {
                                    override fun onProgress(percent: Int, status: String) {
                                        runOnUiThread {
                                            if (!isDestroyed) this@MainActivity.status.text =
                                                "Instalando pacote • ${percent.coerceIn(0, 100)}%"
                                        }
                                    }
                                }, false)
                            check(installed) { "O motor Vita não conseguiu instalar o pacote." }
                        } finally {
                            staged.delete()
                        }
                    }
                    return@task "Importado: $title • instalado pelo motor Vita"
                }
                val game=input.use{games.importArchive(it,title)}
                "Importado: ${game.title} • ${analyze(game)}"
            }
            2->task("Importando pasta…"){val game=games.importTree(uri,"Dump Vita");"Importado: ${game.title} • ${analyze(game)}"}
            6->task("Instalando firmware ou fontes…"){
                val engine = org.vita3k.emulator.NativeLib
                val storage = File(filesDir, "vita-runtime").apply { mkdirs() }
                check(engine.available) { "Motor Vita indisponível." }
                if (!engine.isInitialized()) {
                    check(engine.init(storage.absolutePath)) {
                        "Falha ao iniciar o motor Vita."
                    }
                }
                val staged = File.createTempFile("firmware-", ".PUP", cacheDir)
                try {
                    val input = contentResolver.openInputStream(uri) ?: error("Não foi possível abrir o PUP.")
                    input.use { source -> staged.outputStream().use { target -> source.copyTo(target) } }
                    val version = engine.installFirmware(staged.absolutePath,
                        object : org.vita3k.emulator.data.InstallCallback {
                            override fun onProgress(percent: Int, status: String) = Unit
                        })
                    check(version.isNotBlank()) { "O motor não conseguiu instalar o PUP." }
                    prefs.edit().putInt("vita_firmware_mask", engine.getFirmwareInstallStateMask()).apply()
                    "Instalação concluída: $version"
                } finally {
                    staged.delete()
                }
            }
            5->task("Importando driver Vulkan…"){
                val dir=File(filesDir,"drivers").apply{mkdirs()};val temp=File(dir,"selected.tmp");val target=File(dir,"selected.so")
                try{
                    contentResolver.openInputStream(uri)?.use{input->temp.outputStream().use{output->val buf=ByteArray(65536);var total=0L;while(true){val n=input.read(buf);if(n<0)break;total+=n;require(total<=128L*1024*1024){"Driver excede 128 MiB"};output.write(buf,0,n)}}}?:error("Não foi possível abrir driver")
                    require(temp.length()>=64){"Arquivo de driver inválido"};check(temp.renameTo(target)){"Não foi possível salvar driver"}
                    prefs.edit().putBoolean("custom_driver",true).apply();"Driver importado. Execute o teste Vulkan para verificar o loader real."
                }finally{temp.delete()}
            }
            4->try{sources.add(uri);scanSources()}catch(e:Exception){message=e.message?:"Falha ao adicionar pasta";status.text=message;status.visibility=View.VISIBLE;if(setupView!=null)showSetup()}
            3->try{
                val device="Pitaya Native\nAndroid ${Build.VERSION.RELEASE} (API ${Build.VERSION.SDK_INT})\nModelo: ${Build.MANUFACTURER} ${Build.MODEL}\nABIs: ${Build.SUPPORTED_ABIS.joinToString(", ")}"
                task("Exportando diagnóstico…"){
                    val log=diagnosticLogs()
                    val probe=nativeVulkanProbe()
                    contentResolver.openOutputStream(uri,"wt")?.use{DiagnosticZip.write(it,log,device,BuildConfig.VERSION_NAME,BuildConfig.ENGINE_COMMIT,nativeDiagnostics(0),nativeDiagnostics(1),nativeDiagnostics(2),nativeDiagnostics(3),GuestProbeClient.lastReport(this),probe,nativeDiagnostics(4))}?:error("Não foi possível escrever")
                    "Diagnóstico ZIP exportado"
                }
            }catch(e:Exception){status.text=e.message}
        }
    }
    override fun onDestroy(){drawerPanel?.animate()?.cancel();drawerShade?.animate()?.cancel();worker.shutdown();super.onDestroy()}
}
