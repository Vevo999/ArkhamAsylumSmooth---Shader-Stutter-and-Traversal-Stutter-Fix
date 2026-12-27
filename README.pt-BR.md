<p align="center"><img src="docs/cover.jpg" alt="ArkhamSmooth, correção de engasgos para Batman: Arkham Asylum GOTY"></p>

[English](README.md) | **Português**

# ArkhamSmooth para Arkham Asylum

Uma DLL que reduz os engasgos do Batman: Arkham Asylum GOTY no PC, com tela cheia em janela, legendas nítidas em qualquer resolução e menos objetos surgindo de repente.

## Download

### [⬇ Windows: ArkhamAsylumSmooth-Windows.zip](https://github.com/Vevo999/ArkhamAsylumSmooth---Shader-Stutter-and-Traversal-Stutter-Fix/raw/main/download/ArkhamAsylumSmooth-Windows.zip)

Versão 0.3.14, 4 MB. Para atualizar, extraia por cima da versão antiga, inclusive o `ArkhamSmooth.ini`.

### [⬇ Linux e Steam Deck: ArkhamAsylumSmooth-Linux.zip](https://github.com/Vevo999/ArkhamAsylumSmooth---Shader-Stutter-and-Traversal-Stutter-Fix/raw/main/download/ArkhamAsylumSmooth-Linux.zip)

Versão 0.3.14, 4 MB. **Ainda não testada com o jogo real no Linux**: veja [Linux e Steam Deck](#linux-e-steam-deck).

> [!WARNING]
> **Use um limitador de fps só: o do launcher.** Desligue os limites do RivaTuner (RTSS), do Special K, do painel da NVIDIA ou da AMD e de qualquer outro programa, porque dois juntos se atrapalham. Para usar o do RivaTuner no lugar dele, ponha `ExternalLimiter=1` no `ArkhamSmooth.ini`, que desliga o do launcher.

> [!IMPORTANT]
> **Espere os shaders na primeira vez.** Uma janela prepara todos os 32.413 shaders antes de o jogo abrir. Deixe terminar, e o jogo abre sozinho. Ela aparece de novo depois de atualizar o driver de vídeo.

## Instalar no Windows

1. Feche o jogo. Na Steam, clique nele com o botão direito e escolha **Gerenciar > Ver arquivos locais**.
2. Abra `Binaries`, onde está o `ShippingPC-BmGame.exe`. Se `dinput8.dll` ou `d3d9.dll` já estiverem ali, guarde uma cópia antes.
3. Extraia tudo do zip em `Binaries`.
4. Escolha o limite de fps no launcher e desligue qualquer outro. Para o G-Sync ou FreeSync, escolha um valor um pouco abaixo dos Hz do monitor.
5. Abra o jogo e espere os shaders.

A preparação dos shaders precisa de um driver de vídeo [compatível com o DXVK](https://github.com/doitsujin/dxvk/wiki/Driver-support). Sem ele, o ArkhamSmooth usa o DirectX do Windows e segue sem essa parte.

> [!NOTE]
> **O ArkhamSmooth só rodou no jogo real em um PC**, até a versão 0.3.12; as seguintes só foram testadas em simulador. Esse PC: Windows, versão da Steam, Ryzen 7 9800X3D e RTX 5090. Nele, a tela cheia em janela funciona e o registro mostrou o G-Sync ativo na janela. Outros PCs só foram testados em simulador, com um pequeno programa no lugar do jogo. Conte como foi em [Issues](https://github.com/Vevo999/ArkhamAsylumSmooth---Shader-Stutter-and-Traversal-Stutter-Fix/issues).

## Tela cheia em janela e G-Sync

O jogo ocupa a tela toda em uma janela sem bordas, e assim o Alt+Tab não troca o modo do monitor.

1. No launcher, deixe a **tela cheia ligada** e escolha **a resolução do seu monitor**. Com qualquer outra resolução, o jogo usa a tela cheia comum.
2. Com placa NVIDIA e monitor G-Sync, abra o **Painel de Controle da NVIDIA > Configurar G-SYNC** e marque a opção de ativar **para o modo de janela e de tela cheia**. Sem ela, o G-Sync pode não funcionar em janela.

O `ArkhamSmooth.log` diz se o G-Sync está ativo durante o jogo e qual opção está marcada no painel, nas linhas que começam com `G-Sync`. Para voltar à tela cheia comum, use `BorderlessWindow=0` no `ArkhamSmooth.ini`.

## Linux e Steam Deck

> [!CAUTION]
> **Ninguém jogou com este pacote no Linux ainda.** No GE-Proton 11-20, o executável do próprio jogo carregou o mod e começou a preparar os shaders. Depois, um pequeno programa de teste no lugar do jogo passou em todas as verificações: os 32.413 shaders preparados, e as mudanças no código do jogo, as legendas e a janela sem bordas funcionando. Isso usou vídeo por software, não uma placa de vídeo. Conte como foi em [Issues](https://github.com/Vevo999/ArkhamAsylumSmooth---Shader-Stutter-and-Traversal-Stutter-Fix/issues).

1. Feche o jogo. No Steam Deck, mude para o Modo Desktop.
2. Na Steam, clique no jogo com o botão direito e escolha **Propriedades > Compatibilidade**, depois **Proton 11** ou **GE-Proton 11**.
3. Em **Geral > Opções de inicialização**, cole:
   ```
   WINEDLLOVERRIDES="dinput8,d3d9=n,b" %command%
   ```
4. Escolha **Gerenciar > Ver arquivos locais** e abra `Binaries`. Se `dinput8.dll` ou `d3d9.dll` já estiverem ali, guarde uma cópia antes.
5. Extraia tudo do zip de Linux em `Binaries`.
6. Desligue qualquer outro limitador de fps, inclusive o do Steam Deck e o do MangoHud.
7. Abra o jogo e espere os shaders.

- **Driver de vídeo:** o DXVK 3 pede Mesa 25.0 ou mais novo na AMD, 25.1 na Intel e 575.51.02 na NVIDIA ([lista do DXVK](https://github.com/doitsujin/dxvk/wiki/Driver-support)).
- **Tela do Steam Deck:** use `VrrMargin=0` e `FpsCap=60` (90 no modelo OLED) no `ArkhamSmooth.ini`.
- **Distância dos objetos:** o pacote de Linux vem com `DrawDistance=150` e `LodDistance=150`, para poupar placas de vídeo mais fracas. Em um PC forte, ponha 0 nos dois, que escolhe pelo processador como no Windows.
- **O jogo não abre:** apague `d3d9.dll`. O jogo passa a usar o do próprio Proton, sem a preparação dos shaders.
- **Desinstalar:** como no Windows, e tire a opção de inicialização.

## Funciona com o Advanced Launcher

O ArkhamSmooth foi feito para funcionar com o [Advanced Launcher](https://www.nexusmods.com/batmanarkhamasylum/mods/117), de Neato, e os dois são usados juntos no PC de teste. Escolha resolução, MSAA, sombras e PhysX no launcher normalmente.

O ArkhamSmooth define estas opções no lugar do launcher. Mude-as em `ArkhamSmooth.ini`:

| Opção | Com o ArkhamSmooth | Em `ArkhamSmooth.ini` |
|---|---|---|
| Limite de fps | O que você escolheu no launcher. `FpsCap=1000` usa o limitador do ArkhamSmooth no lugar dele, 5% abaixo dos Hz do monitor. `ExternalLimiter=1` deixa isso para o RivaTuner ou outro programa | `FpsCap`, `VrrMargin`, `ExternalLimiter` |
| Tela cheia | Janela sem bordas | `BorderlessWindow` |
| VSync | Desligado. Sem G-Sync ou FreeSync, use 1 se a imagem aparecer cortada | `VSync` |
| Suavização do mouse | Desligada | `DirectMouse` |
| Memória para texturas | Escolhida pela placa de vídeo e pela RAM | seções `[Override:...]` |
| Distância em que os objetos aparecem | 200 a 400% da do jogo no Windows, conforme o processador | `DrawDistance` |
| Distância em que os modelos ficam mais simples | 200 a 300% no Windows, conforme o processador | `LodDistance` |

## O que ele faz

- Prepara todos os shaders do jogo antes da primeira partida.
- Carrega e descarrega áreas em passos menores por quadro, e lê os arquivos do jogo para a RAM com antecedência.
- Manda as texturas de uma sala nova para a placa de vídeo antes de aparecerem, um pouco por quadro.
- Desenha as legendas com letras próprias no tamanho real da tela, nítidas em 4K. Alfabetos que essas letras não têm usam as do jogo.
- Tem um limitador de fps próprio, opcional, que acompanha os Hz do monitor (`FpsCap=1000`).
- Diminui o atraso dos controles: tira um quadro da fila quando o PC tem folga e desliga a suavização do mouse.
- Mostra objetos, árvores e cenário de mais longe, para menos deles surgirem de repente.
- Divide entre várias threads a busca que o jogo faz ao limpar a memória.
- Guarda os tecidos do PhysX já preparados, para cada um travar menos o jogo.
- Adapta-se ao PC: monitor, placa de vídeo, memória e processador.

Ele muda o jogo só na memória, nunca o programa nem os arquivos de dados no disco. Se um trecho do código do jogo não for encontrado, aquela mudança fica desligada.

Ele não elimina todos os engasgos. No PC de teste (4K, monitor de 240 Hz), com limite de 200 fps, uma partida de 173 segundos com a versão 0.3.3 teve média de 196,7 fps, incluindo o carregamento. 99% dos quadros levaram 6,8 ms ou menos, e o registro listou 32 engasgos, a maioria durante o carregamento.

## Se algo der errado

Mude estas opções em `ArkhamSmooth.ini`:

- **Um objeto pisca ao aparecer:** `AsyncPipelines=0`
- **Fps baixo em lugares abertos:** `DrawDistance=100` e `LodDistance=100`
- **Áreas aparecem atrasadas:** `LoadSliceUs=0`
- **Legendas grandes ou pequenas demais:** `SubtitleScale=80` ou `130`, e 0 para as do jogo
- **Defeito na tela cheia em janela:** `BorderlessWindow=0`. Se a tela ficar preta depois disso, também `ExclusiveFullscreen=0`
- **O jogo não abre:** `Renderer=windows`
- **O jogo fecha sozinho:** tente `UnloadSliceUs=0`, depois `ClothAhead=0`, `GcThreads=0`, `ClothCache=0` e `FastEvents=0`

O `ArkhamSmooth.log` lista os engasgos e o que acontecia em cada um. Ele contém caminhos de pastas, que podem incluir o seu nome de usuário do Windows, então confira antes de compartilhar.

**Desinstalar:** apague a pasta `ArkhamSmooth`, `ArkhamSmooth.ini`, `ArkhamSmooth.log`, `README-LEIAME.txt`, `dinput8.dll` e `d3d9.dll`, e devolva os arquivos guardados no passo 2. Se você mudou opções dentro do jogo, confira-as no launcher.

## Compilar

`src/build.sh` gera a `dinput8.dll` e o preparador de shaders com o mingw-w64 (i686). A `d3d9.dll` é o DXVK 3.2.1 com [este patch](third-party/dxvk/dxvk-3.2.1-async-asylum.patch), compilado em 32 bits conforme as instruções do próprio DXVK. O simulador em `test` precisa de arquivos da sua própria cópia do jogo, que não estão incluídos.

## Créditos e aviso legal

Este é um projeto de fã, não oficial. Não tem ligação com a Warner Bros., a Rocksteady ou a DC, nem aprovação delas. Batman: Arkham Asylum e a arte da capa pertencem aos seus donos. Nenhum arquivo do jogo está incluído, e é preciso ter a sua própria cópia do jogo.

O [DXVK](https://github.com/doitsujin/dxvk) é de Philip Rebohle e colaboradores, sob a [licença zlib](third-party/dxvk/LICENSE). A `d3d9.dll` daqui é uma versão modificada, então não envie problemas dela ao DXVK. As letras das legendas vêm da [Rokkitt](https://github.com/googlefonts/RokkittFont), sob a [SIL Open Font License](third-party/rokkitt/OFL.txt).
