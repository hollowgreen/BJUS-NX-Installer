# BJUS NX Installer — 0.1.4 Experimental

Instalador homebrew **não oficial** para tentar executar os recursos de *Beyond Jump Ultimate Stars* (BJUS), criado por Icarus e colaboradores, através do [Ikemen NX v0.3.0](https://github.com/juanp9180-cmyk/ikemen-nx/releases/tag/v0.3.0).

**Este repositório contém apenas o launcher original, sua arte, código, documentação e testes.** Não inclui o jogo, personagens, músicas, gráficos, saves, executáveis de Windows ou o binário do motor Ikemen NX. O motor é obtido diretamente de sua release pública, com hash fixado. Recursos do jogo são solicitados ao servidor de distribuição que o atualizador oficial do BJUS já usa. Não há afiliação com Nintendo, Icarus, Ikemen GO ou Ikemen NX. Os direitos dos recursos permanecem com seus respectivos criadores.

## Atualização 0.1.4

- Indicador de bateria do console no menu e no download, com porcentagem e estado de carregamento, atualizado periodicamente.
- Se o serviço de energia não estiver disponível, o launcher continua funcionando e mostra `--%`. Se apenas o estado exato estiver indisponível, indica a conexão do carregador quando possível.
- O funcionamento não altera as configurações de energia, arquivos do jogo, downloads parciais nem modos de conexão.

## Atualização 0.1.3

Modo Automático (padrão: testa 3, 6 e 10 conexões, comparando a taxa de bytes realmente recebidos; mantém a melhor, preferindo menos pressão quando a diferença for inferior a 10%), Turbo (10), Rápido (3) e Normal (1), alternáveis por Y. A fila mantém novos arquivos entrando assim que uma transferência termina, sem esperar o maior arquivo do lote. A tela mostra transferências ativas e limite configurado. Se houver erro de transporte, reduz o paralelismo; se o servidor retornar 429/503, pausa e recomenda retomar com menos conexões. Os arquivos parciais e já verificados continuam aproveitados. O ganho real depende da rede, do servidor e do microSD.

## Atualização 0.1.2

Interface gráfica nativa em 720p, tema azul-escuro, progresso, MB/s reais de bytes recebidos (exclui dados já baixados), estimativa de duração e quantidade restante. O modo rápido usa até três conexões HTTPS simultâneas para processar milhares de arquivos pequenos, com fallback individual para o caminho sequencial. Pressione Y no menu para alternar entre modo rápido e normal. Não há promessa de uma velocidade específica. O formato de downloads parciais é o mesmo da 0.1.1.

O botão **Atualizar aplicativo (GitHub)** consulta as releases do próprio launcher, valida tamanho, SHA-256, título e versão do NRO e troca apenas o NRO com confirmação. A primeira instalação da 0.1.2 exige substituir manualmente o NRO; as próximas podem ser feitas pelo menu. Os downloads e os arquivos do jogo permanecem intactos.

Se houver problema gráfico, segure L ao abrir o NRO para usar o menu de texto de emergência (sem mudar o jogo nem as configurações). As capturas de prévia são renderizações do próprio código em PC; a aparência gráfica, velocidade real e atualização interna ainda precisam de teste no Switch.

## Atualização 0.1.1

Corrige a provável causa do encerramento da 0.1.0 antes de aparecer o menu: o backend POSIX de aleatoriedade de libsodium busca um dispositivo não disponível no Horizon. O launcher usa o CSPRNG nativo de libnx e adia a inicialização de rede e criptografia até depois de apresentar o menu. O arquivo `/switch/BJUS/boot.log` registra apenas passos locais de inicialização, sem dados pessoais. Substitua somente o NRO. A correção ainda precisa ser confirmada no hardware.

## Índice

1. [Instalação](#instalação)
2. [Menu e atualização](#menu-e-atualização)
3. [Compatibilidade experimental](#compatibilidade-experimental)
4. [Segurança e limites](#segurança-e-limites)
5. [Compilar](#compilar)
6. [Créditos](#créditos)

## Instalação

1. Baixe `BJUS.nro` da seção Releases.
2. Coloque o único arquivo em `/switch/BJUS/BJUS.nro` do microSD.
3. Abra o Homebrew Menu **em modo título** (normalmente segurando R ao iniciar um título instalado). Não use apenas o Álbum para jogar: o modo applet é muito limitado em RAM.
4. Abra BJUS NX - Instalador, selecione **Baixar jogo**, confira o tamanho e confirme com A.
5. Depois que a instalação terminar, selecione **Jogar**.

Na primeira instalação a versão consultada (1.0.16) possui 8.073 arquivos de dados elegíveis, 43.235.548.029 bytes (~40,27 GiB), mais ~38 MiB do motor. Reserve no mínimo **45 GiB livres**; não são transferidos via FTP a partir do computador. O aplicativo não muda o sistema, a CFW, o cartão de outros jogos nem as configurações de internet. O cartão precisa permanecer inserido durante a gravação.

## Menu e atualização

- **Baixar jogo**: consulta o manifesto assinado e apresenta o tamanho, antes de baixar.
- **Atualizar / retomar**: compara versão, caminhos, tamanhos e hashes do manifesto instalado. Baixa apenas os arquivos novos ou modificados; preserva downloads já validados. B pausa; reabra o launcher para continuar.
- **Jogar**: abre `game/ikemen.nro` sem exigir rede ou atualização. Retorne ao Homebrew Menu para reabrir o instalador.
- **Verificar arquivos**: recalcula os hashes dos dados instalados, útil para reparar corrupção. Pode levar tempo.
- **Atualizar aplicativo**: procura atualização do próprio NRO no GitHub, sem alterar o jogo.
- **Sair**: retorna sem instalar nada.

Arquivos são baixados separadamente em `/switch/BJUS/download/` e movidos para `/switch/BJUS/game/` após a verificação. Downloads antigos incompletos permanecem para retomada. Não apague essas pastas enquanto uma instalação estiver pendente. Atualizações não mexem em `save/config.ini` nem em saves pessoais; apenas dados marcados no escopo do pacote original são gerenciados. Uma atualização que foi interrompida durante a aplicação bloqueia **Jogar** até ser retomada, para não iniciar um jogo inconsistente.

## Compatibilidade experimental

O BJUS usa uma variante personalizada do Ikemen GO, com APIs adicionais. O Ikemen NX disponível é uma adaptação do motor padrão: **não é uma compilação do motor modificado do BJUS**. Portanto, abertura, interface, controles, desempenho, luta e modos 2.5D/3D/online ainda precisam de confirmação em hardware real. Não prometemos que todos os personagens ou fases executem. O primeiro inicializador usa resolução interna 960x540, carregamento em segundo plano, baixa memória do menu e áudio em fluxo do SD. Partes de Windows são excluídas.

O launcher gráfico e o instalador foram compilados para ARM64 e validada em testes de Linux com dados sintéticos (manifestos assinados, caminhos inseguros, retomada, atualização incremental, reparo, downgrade, preservação de configurações). A assinatura da versão 1.0.16 e o hash do manifesto original foram verificados; cabeçalhos HTTP e tamanhos coincidiram numa amostra de 22 objetos do catálogo. A fila contínua de dez conexões, pausa/retomada e seleção automática também foram testadas com conteúdo sintético local. A consulta de metadados pelo código do instalador foi confirmada até a tela de confirmação, sem iniciar o download; a retomada de três conexões simultâneas foi testada com somente três pequenas definições de texto; retomada HTTP 206 com SHA-256 verificada em uma única definição textual de 287 bytes. Não baixamos o catálogo inteiro nem testamos o jogo no Switch. Se o servidor não disponibilizar um objeto, o instalador pausa com erro em vez de alegar sucesso.

## Segurança e limites

- HTTPS com validação padrão de certificado e hostname.
- Verificação Ed25519 do manifesto com a chave pública do atualizador original; SHA-256 por arquivo, tamanho e identidade do jogo. Rejeição de versões anteriores, caminhos relativos inseguros, duplicidades e binários incompatíveis.
- O motor externo é fixado a uma versão, tamanho e SHA-256, não executado automaticamente ao baixar.
- O download não utiliza a conta Steam, pareamento, login ou dados pessoais do usuário.
- A disponibilização dos dados depende da infraestrutura original; não há espelhamento dos recursos do jogo neste repositório.
- O tamanho no cartão pode variar quando o criador lança novas versões ou mantém arquivos de usuário. A primeira carga de milhares de arquivos pode ser longa. Não desligue durante a aplicação.

## Compilar

Requer devkitPro/devkitA64, libnx, ferramentas `nacptool`/`elf2nro`, portlibs Switch: curl, mbedTLS, libsodium, Jansson, zlib. A imagem SDK usada no primeiro build tem libnx 4.12.0, curl 7.69.1, mbedTLS 2.28.10, libsodium 1.0.20, Jansson 2.11 e zlib 1.3.1. Com as dependências instaladas:

```bash
make
```

O resultado é `out/BJUS.nro`. A fonte bitmap incorporada foi gerada de DejaVu Sans (licença em `licenses/dejavu.txt`); `scripts/gen_font.py` permite regenerá-la com Pillow. `tests/core_test.cpp` e `tests/transaction_test.cpp` contêm os testes nativos do instalador (fixtures sintéticas; o teste de transação aceita o binário público do motor, conferido por hash). Os testes `preflight.cpp` e `http_smoke.cpp` consultam apenas metadados e uma definição textual pequena, sem baixar mídias; não há chaves privadas reais, downloads do BJUS ou arquivos de configuração pessoais no pacote.

## Créditos

- BJUS: Icarus e colaboradores, seus criadores e detentores dos recursos.
- [Ikemen GO](https://github.com/ikemen-engine/Ikemen-GO) e [Ikemen NX](https://github.com/juanp9180-cmyk/ikemen-nx).
- devkitPro, switchbrew/libnx, curl, mbedTLS, libsodium, Jansson, zlib. Consulte `licenses/` para as licenças das bibliotecas utilizadas.
- O launcher, sua lógica de instalação e o ícone textual são originais (MIT).
