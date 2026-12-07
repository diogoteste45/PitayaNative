# Build de jogo no próprio PitayaNative (privado)

1. No navegador do celular, abra [Settings](https://github.com/diogoteste45/PitayaNative/settings) → General → Danger Zone → Change repository visibility → Make private. O app do GitHub pode não oferecer todos esses controles; use o site em modo desktop.
2. Confirme que o repositório está marcado **Private**. Não use fork público. Em Releases, crie a tag `assets-v1` e anexe o seu `eboot.bin` já descriptografado. Opcionalmente, anexe os arquivos plaintext `.suprx` de `sce_module/` como assets individuais na mesma release (até 7, total 64 MiB). Não anexe `data/`, `sce_pfs/`, `sce_sys/`, saves, chaves ou o arquivo .7z. Nunca faça commit do arquivo.
3. Actions → **Guest input ingestion** → Run workflow na branch main. Valida formato, SHA-256 local e loader; publica apenas o relatório sanitizado no artifact privado. Não publica o dump nem o hash de entrada.
4. Actions → **Guest compatibility report** → Run workflow. Baixe `compatibility-report`, mesmo se a geração não for possível.
5. Actions → **Guest ARM64 recompile** → Run workflow. Se passar, baixe `guest-arm64` (libguest.so + checksum de saída) e o relatório. A biblioteca ainda não é um APK de jogo executável.

Cada workflow baixa novamente o asset fixo da release, revalida o formato, calcula seu hash local e compara com o digest SHA-256 informado pela API da release quando disponível. Não substitua o asset entre runs; o hash não é publicado nem compartilhado entre jobs. Os três workflows são manuais, exigem privacidade tanto no evento quanto via API ao vivo e executam o guard de arquivos versionados. Revalidam privacidade antes de publicar resultados; não há token pessoal adicional. Nunca altere a visibilidade enquanto houver release, artifacts, logs ou runs privados; exclua os dados primeiro. A mudança de visibilidade durante um job não é atomicamente bloqueável pelo Actions. Os artifacts expiram em sete dias.

O CI automático usa somente um ELF original construído no runner e testa a rejeição de arquivo versionado, de repositório público e de digest incorreto. Um adaptador local sintético testa o download sem usar nenhuma release real, e os jobs de produção nunca usam esse adaptador. Nenhum modo de fixture está disponível nos workflows de produção. O guard inspeciona os blobs realmente versionados no índice Git, permite apenas código-fonte UTF-8 e quatro submódulos conhecidos (três dependências e uma referência de pesquisa não compilada), rejeita binários, nomes e extensões de jogo e tamanhos excessivos. Ainda não identifica todo conteúdo proprietário codificado como texto nem audita todo o histórico. Não use GitHub como armazenamento de dumps públicos.

## Diagnóstico no celular

No APK de teste, use a análise de compatibilidade de um arquivo local e **Exportar diagnóstico**. O ZIP inclui `compatibility.txt` (contagens estáticas e categorias de NIDs/USSE) e `guest-faults.txt` (falhas guest controladas, PC, thread, último NID e registradores). Não inclui executável nem C++ gerado. O teste watchdog no menu de desenvolvedor executa apenas o fixture original. Não confunda o APK do engine com a biblioteca ARM64 privada de um jogo. Se o loader rejeitar o arquivo, o relatório registra a categoria e, quando disponível, números de relocação; não execute ou publique arquivos para contornar o erro.

## Importar a pasta completa no Android (sem PC)

1. Extraia seu próprio arquivo .7z no celular, fora do app. Abra o PitayaNative e toque em **Importar → Pasta de jogo → Selecionar pasta**.
2. Selecione a pasta que contém `eboot.bin`, `data/`, `sce_module/` e `sce_sys/` (não a pasta pai `app/`). Autorize a leitura persistente no seletor Android. O launcher registra URI/document ID e título/ID do `param.sfo`. Os dados grandes continuam na pasta original; apenas a análise usa cópias temporárias limitadas de eboot e módulos. VPK ainda usa cópia local.
3. Em Detalhes, use **Testar leitura SAF** para verificar abertura, leitura, seek, stat do eboot e listagem da pasta por `app0:/` e `ux0:/app/<TITLEID>/`. A pasta de dados salvos fica privada por entrada de biblioteca. A montagem é somente leitura; o teste não executa o jogo.
4. Toque em **Relatório de compatibilidade** e depois **Configurações → Desenvolvedor → Exportar diagnóstico ZIP**. O `compatibility.txt` informa contagens e NIDs, possíveis fornecedores internos ou externos, módulos rejeitados e requisito de acesso plaintext. Compartilhe somente o relatório sanitizado, não o executável nem os módulos.

**PFS:** a presença da pasta `sce_pfs/` é apenas um sinal de metadados, não prova de criptografia ou de descriptografia. O motor precisa que os arquivos em `data/` e `sce_module/` já estejam acessíveis em plaintext. Não implementa montagem/decrypt de PFS, não usa chaves, não tenta contornar proteção. O CI não recebe essas pastas, portanto não pode concluir se os assets locais são plaintext. Se o relatório apontar encrypted SELF, unknown SELF compression ou invalid compressed plaintext segment, o loader rejeitou o contêiner; não interprete isso como compatibilidade. Os módulos externos são apenas candidatos estáticos; inicialização, TLS multimódulo e compatibilidade com todos os provedores SAF ainda não completos. Compilado/jogável continuam falsos até haver runtime validado.

### Executável com formato desconhecido

Se `reason=unrecognized executable header`, o arquivo não começa com ELF ou SELF. Isso não prova criptografia PFS. O loader rejeita o arquivo antes de analisar NIDs. Verifique a integridade do próprio dump e use uma exportação já legível/compatível. A simples extração de um arquivo compactado não altera a proteção interna do conteúdo. Nenhuma tentativa de descriptografia é feita pelo motor.

## Instalação de arquivo compactado

O importador detecta ZIP/VPK ou 7z pelo cabeçalho e aceita uma pasta de jogo única, inclusive `app/TITLEID/` dentro do pacote. Extrai em staging privado, limita quantidade de entradas e bytes, rejeita travessia, normaliza nomes convencionais e registra o título do SFO. Para economizar armazenamento, continue preferindo SAF na pasta já extraída. O 7z pode precisar de espaço temporário adicional e usa limite de memória de 64 MiB para LZMA/LZMA2. Esta etapa não descriptografa executáveis ou assets protegidos; um cabeçalho desconhecido aparece como bloqueio, não como jogo jogável. CI usa somente fixtures originais.

A seleção SAF também aceita uma pasta pai contendo um único jogo (busca limitada a três níveis e 256 pastas). O ícone local `sce_sys/icon0.png` é lido com limite de tamanho e resolução, sem copiar os assets; o launcher mostra a logo genérica apenas se o ícone não estiver legível. Cabeçalho desconhecido é sinalizado separadamente da importação da pasta.
