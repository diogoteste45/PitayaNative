# Build privado pelo celular

**Não use fork público.** O GitHub não tem um botão geral para subir artifacts do Actions pelo app. Use o site github.com no navegador (modo desktop se necessário), logado na mesma conta.

1. Abra https://github.com/new e crie `PitayaNative-Private`, com visibilidade **Private**.
2. Crie os arquivos `.github/workflows/ingest.yml` e `.github/workflows/recompile.yml` copiando o conteúdo dos dois arquivos deste diretório. Faça commit na branch padrão do privado.
3. No privado, Releases → Draft a new release → tag `assets-v1`. Anexe somente seu `eboot.bin` já em plaintext; publique a release privada. Nunca inclua chaves.
4. Actions → Private input ingestion → Run workflow → `assets-v1`. Copie o número do run concluído.
5. Actions → Private guest AOT → Run workflow → informe o número e o SHA completo de uma revisão pública aprovada que contenha este template. Baixe `compatibility-report` e, se compilou, `private-guest-arm64`.

O token automático do repositório tem somente leitura de contents/actions; não crie PAT. Os artifacts do privado têm retenção de 7 dias. O fluxo verifica privacidade antes de aceitar input, valida o run de ingestão e fixa o código público por SHA. Não publica C++ nem log bruto. A saída é uma biblioteca, **não** um APK comercial executável. O CI público usa apenas ELF original criado por fixture.py e não tem entrada externa. Não torne o repositório privado público.
