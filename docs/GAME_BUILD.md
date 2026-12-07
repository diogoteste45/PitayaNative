# Build de jogo no próprio PitayaNative (privado)

1. No navegador do celular, abra [Settings](https://github.com/diogoteste45/PitayaNative/settings) → General → Danger Zone → Change repository visibility → Make private. O app do GitHub pode não oferecer todos esses controles; use o site em modo desktop.
2. Confirme que o repositório está marcado **Private**. Não use fork público. Em Releases, crie a tag `assets-v1` e anexe somente o seu `eboot.bin` já descriptografado. Nunca faça commit do arquivo.
3. Actions → **Guest input ingestion** → Run workflow na branch main. Valida formato, SHA-256 local e loader; não publica o dump nem o hash de entrada.
4. Actions → **Guest compatibility report** → Run workflow. Baixe `compatibility-report`, mesmo se a geração não for possível.
5. Actions → **Guest ARM64 recompile** → Run workflow. Se passar, baixe `guest-arm64` (libguest.so + checksum de saída) e o relatório. A biblioteca ainda não é um APK de jogo executável.

Cada workflow baixa novamente o asset fixo da release, revalida o formato e calcula seu hash local. Não substitua o asset entre runs; o hash não é publicado nem compartilhado entre jobs. Os três workflows são manuais, exigem privacidade tanto no evento quanto via API ao vivo e executam o guard de arquivos versionados. Revalidam privacidade antes de publicar resultados; não há token pessoal adicional. Nunca altere a visibilidade enquanto houver release, artifacts, logs ou runs privados; exclua os dados primeiro. A mudança de visibilidade durante um job não é atomicamente bloqueável pelo Actions. Os artifacts expiram em sete dias.

O CI automático usa somente um ELF original construído no runner e testa a rejeição de arquivo versionado e de repositório público. Nenhum modo de fixture está disponível nos workflows de produção. O guard inspeciona os blobs realmente versionados no índice Git, permite apenas código-fonte UTF-8 e três submódulos conhecidos, rejeita binários, nomes e extensões de jogo e tamanhos excessivos. Ainda não identifica todo conteúdo proprietário codificado como texto nem audita todo o histórico. Não use GitHub como armazenamento de dumps públicos.
