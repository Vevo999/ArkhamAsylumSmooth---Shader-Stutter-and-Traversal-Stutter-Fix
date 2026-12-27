ArkhamSmooth para Batman: Arkham Asylum GOTY, versao 0.3.15
==========================================================
(English below)

INSTALAR
1. Feche o jogo. Na Steam: botao direito no jogo > Gerenciar > Ver arquivos locais.
2. Abra a pasta Binaries, onde esta o ShippingPC-BmGame.exe.
3. Se ja existir um d3d9.dll ou dinput8.dll ali, guarde uma copia fora da pasta.
4. Extraia tudo deste zip dentro de Binaries, por cima.
5. Use um limitador de fps so: o do launcher ou, com ExternalLimiter=1, o do RivaTuner.
6. Abra o jogo como sempre, inclusive pelo Advanced Launcher.

Na primeira vez aparece uma janela que prepara todos os shaders. Deixe terminar: o jogo abre
sozinho depois. Ela so volta se o driver de video for atualizado. Se for interrompida, continua
de onde parou.

SERVE PARA O MEU PC?
A DLL olha o PC e se ajusta sozinha:
- Limite de fps: vale o que voce escolheu no launcher. Para G-Sync ou FreeSync, escolha la um valor
  um pouco abaixo dos Hz do monitor.
- Placa de video: com um driver Vulkan recente (NVIDIA, AMD ou Intel) usa o DXVK. Sem ele, usa o
  DirectX do Windows; nesse caso a preparacao dos shaders nao funciona, o resto sim.
- Memoria: a area para texturas diminui em placas ou PCs com pouca memoria.
- Outra versao do executavel (GOG, Epic): os pontos do codigo sao procurados. O que nao for
  encontrado fica desligado, sem impedir o jogo de abrir.
Linux e Steam Deck: opcao de inicializacao WINEDLLOVERRIDES="dinput8,d3d9=n,b" %command%
As versoes ate a 0.3.14 foram jogadas em um unico PC, com Windows. A 0.3.15 so foi
testada em simulador, com um programa no lugar do jogo. Veja
ArkhamSmooth.log se algo falhar.

NOVO NA 0.3.15
- Quando a fisica atrasa um quadro na chegada de uma area, o resto do trabalho dessa area fica para
  o quadro seguinte, em vez de somar no mesmo.
- Objetos que quebram carregam sem que o jogo leia os dados um byte por vez.

NOVO NA 0.3.14
- ExternalLimiter=1 desliga o limite do launcher e o nosso, para quem limita o fps com o RivaTuner
  ou outro programa. Nesse caso o modo de latencia baixa quase nao entra.
- O modo de latencia baixa sai no mesmo quadro em que uma area comeca a carregar, e volta depois de
  8 segundos sem carga.

NOVO NA 0.3.13
- Ao carregar uma area, o jogo as vezes girava a toa na thread principal, esperando outras threads,
  ate acabar o tempo daquele quadro. Agora ele segue e continua a carga no quadro seguinte.

NOVO NA 0.3.12
- As texturas de uma sala nova vao para a placa de video antes de aparecer, um pouco por quadro.
  Antes iam todas no quadro em que apareciam, o que dava um engasgo ao chegar em portas. Copie
  tambem o d3d9.dll novo.
- O modo de latencia baixa espera 3 segundos depois de cada carregamento para voltar.

NOVO NA 0.3.11
- Sem limite de fps nosso (FpsCap=0): vale o do launcher, com o limitador do proprio jogo. Copie
  tambem o ArkhamSmooth.ini novo, porque o antigo tem FpsCap=1000. Quem preferir o nosso limite,
  5% abaixo dos Hz do monitor, usa FpsCap=1000.
- Areas novas entram no mundo um objeto por vez, e os objetos da area que ficou para tras vao
  embora em varios quadros (SpreadPurge=1), para diminuir os engasgos ao andar pelo mapa.
- HitchDetail=1 guarda no ArkhamSmooth.log a causa dos engasgos pequenos.

NOVO NA 0.3.9
- O limite de fps nao para mais em 200: fica so a regra de 5% abaixo dos Hz de cada monitor. No PC
  de teste, um monitor de 240 Hz nao acompanhava os 200 fps e a camera perdia a fluidez.
  Copie tambem o ArkhamSmooth.ini novo, porque o antigo tem FpsCap=200.

NOVO NA 0.3.8
- De volta o modo de latencia baixa (LowLatency=1), que tinha saido na 0.3.7.
- Teste de fluidez (SmoothTest=1): F9 troca o limite de fps durante o jogo, e o ArkhamSmooth.log
  guarda as medidas de cada modo.

NOVO NA 0.3.7
- Sem o modo de latencia baixa, so nesta versao.
- Corrigido o limite de fps em menus muito leves, que na 0.3.6 podia ser ultrapassado.

NOVO NA 0.3.6
- Telas de carregamento com video: o jogo passava mais da metade do tempo parado, esperando o
  limite de fps. Agora ele usa esse tempo para carregar.
- O limite de fps do proprio jogo fica desligado de vez quando o do ArkhamSmooth esta ligado.
- O ArkhamSmooth.log nao conta mais o video do carregamento, de 30 imagens por segundo, como
  engasgo.

NOVO NA 0.3.5
- Corrigida a tela cheia em janela: com o DXVK, o driver ainda tratava a janela como tela cheia
  exclusiva, e o Alt+Tab continuava lento.
- Em placas NVIDIA, o ArkhamSmooth.log diz qual opcao de G-Sync esta marcada no painel.

NOVO NA 0.3.4
- Tela cheia em janela: a imagem fica numa janela sem bordas que cobre o monitor, e o Alt+Tab nao
  troca o modo da tela. Deixe a tela cheia ligada no launcher e a resolucao igual a do monitor. Com
  outra resolucao, o jogo usa a tela cheia comum.
- G-Sync em janela: no Painel de Controle da NVIDIA, abra "Configurar G-SYNC" e marque a opcao
  para o modo de janela e de tela cheia.

NOVO NA 0.3.3
- O driver pode usar a tela cheia exclusiva com o DXVK, que o G-Sync e o FreeSync podem exigir.
- Em placas NVIDIA, o ArkhamSmooth.log diz se o G-Sync esta ativo durante o jogo.

NOVO NA 0.3.2
- Corrigido um erro das versoes 0.3.0 e 0.3.1: arvores, arbustos e plantas ficavam transparentes
  antes da troca de modelo e so apareciam de perto.

NOVO NA 0.3.1
- Objetos pequenos aparecem de muito mais longe. O jogo escondia cada um pelo tamanho que teria
  em 1280x720, e em 4K ele surgia tres vezes maior na tela. Agora vale a resolucao real.
- DrawDistance e LodDistance aceitam ate 1000, e 0 escolhe pelo processador.

NOVO NA 0.3.0
- Objetos aparecem ao dobro da distancia, e os pequenos com a metade do tamanho na tela.
- Cenario e personagens trocam para o modelo simples ao dobro da distancia.
- As texturas nitidas chegam ao dobro da distancia, enquanto houver memoria para elas.
- Tecidos novos do PhysX sao preparados fora do jogo: comecam a balancar alguns quadros depois.
- Areas que ficaram para tras saem do mundo em varios quadros, e nao em um so.
Mais objetos na tela pedem mais do PC. Em um PC mais fraco, use DrawDistance=150 ou 100, e LodDistance=100.

NOVO NA 0.2.0
- Legendas desenhadas com letra propria no tamanho real da tela: nitidas em 4K e sem os pontos
  que apareciam embaixo delas. Alfabetos que a letra nao tem usam a letra original do jogo.
- Limite de fps do launcher ignorado.
- Menos engasgos: tecidos do PhysX guardados (a primeira vez de cada um ainda e preparada),
  limpeza de memoria em varios nucleos, criacao de shaders e avisos entre threads mais rapidos.

ADVANCED LAUNCHER
Resolucao, MSAA, sombras, PhysX e as demais opcoes continuam no launcher. Estas passam a ser
decididas no ArkhamSmooth.ini: VSync, suavizacao do mouse, memoria para texturas
e distancia das marcas e destrocos. O limite de fps e o do launcher, a nao ser que voce
ponha outro numero em FpsCap.

SE ALGO DER ERRADO (no ArkhamSmooth.ini)
- Um objeto pisca ao aparecer:      AsyncPipelines=0
- Areas aparecem atrasadas:         LoadSliceUs=0
- O fps caiu em lugares abertos:    DrawDistance=100 e LodDistance=100
- Um objeto errado visto de longe:  DrawDistance=100, depois LodDistance=100
- Legenda grande ou pequena demais: SubtitleScale=80 ou 130 (0 = original)
- Imagem cortada sem G-Sync:        VSync=1
- Voltar para a tela cheia comum:   BorderlessWindow=0
- O jogo nao abre com o DXVK:       Renderer=windows
- O jogo fecha sozinho: tente       UnloadSliceUs=0, depois ClothAhead=0, depois GcThreads=0,
  depois ClothCache=0, depois FastEvents=0
O ArkhamSmooth.log, na mesma pasta, diz o que foi ligado e lista os engasgos. Ele contem caminhos
de pastas, que podem incluir o seu nome de usuario do Windows.

DESINSTALAR
Apague dinput8.dll, d3d9.dll, a pasta ArkhamSmooth e os arquivos ArkhamSmooth.ini,
ArkhamSmooth.log e README-LEIAME.txt, e devolva os arquivos que guardou no passo 3. Se voce
mudou as opcoes dentro do jogo com a DLL instalada, o jogo pode ter gravado os valores dela:
confira o limite de fps e o resto no launcher.


ENGLISH
=======
INSTALL
1. Close the game. In Steam: right-click the game > Manage > Browse local files.
2. Open the Binaries folder, where ShippingPC-BmGame.exe is.
3. If there is a d3d9.dll or dinput8.dll already, keep a copy outside the folder.
4. Extract everything in this zip into Binaries.
5. Use one fps limiter only: the launcher's or, with ExternalLimiter=1, the one in RivaTuner.
6. Start the game as usual, from the Advanced Launcher too.

The first time, a window prepares all shaders. Let it finish: the game then opens by itself. It
comes back only after a video driver update. If interrupted, it goes on from where it stopped.

DOES IT FIT MY PC?
The DLL looks at the PC and adapts:
- Fps cap: the one you chose in the launcher. For G-Sync or FreeSync, choose a value there that is
  a little below the refresh rate of your monitor.
- Video card: with a recent Vulkan driver (NVIDIA, AMD or Intel) it uses DXVK. Otherwise it uses
  the DirectX of Windows; then shaders are not prepared, and the rest works.
- Memory: less memory for textures on video cards or PCs with little of it.
- Another version of the exe (GOG, Epic): the places in the code are searched for. What is not
  found stays off, and the game still opens.
Linux and Steam Deck: launch option WINEDLLOVERRIDES="dinput8,d3d9=n,b" %command%
Versions up to 0.3.14 were played on a single PC, with Windows. 0.3.15 was only tested in
a simulator, with a small program in place of the game. See
ArkhamSmooth.log if something fails.

NEW IN 0.3.15
- When physics makes a frame late as an area comes in, the rest of the work for that area goes to
  the next frame instead of adding to the same one.
- Breakable objects load without the game reading their data one byte at a time.

NEW IN 0.3.14
- ExternalLimiter=1 turns off the launcher's fps limit and ours, for those who limit the fps with
  RivaTuner or another program. The low latency mode is then hardly ever active.
- The low latency mode goes off in the same frame in which an area starts to load, and comes back
  after 8 seconds without loading.

NEW IN 0.3.13
- While loading an area, the game sometimes kept its main thread busy with nothing but waiting for
  other threads, until the time of that frame was up. It now goes on with the loading in the next
  frame.

NEW IN 0.3.12
- The textures of a new room go to the video card before they are seen, a little in each frame.
  They all went in the frame that first showed them, which made a stutter when arriving at doors.
  Copy the new d3d9.dll too.
- The low latency mode waits 3 seconds after each loading before it comes back.

NEW IN 0.3.11
- No fps cap of ours (FpsCap=0): the launcher's counts, with the game's own limiter. Copy the new
  ArkhamSmooth.ini too, because the old one has FpsCap=1000. If you prefer our cap, 5% below the
  refresh rate of the monitor, use FpsCap=1000.
- New areas enter the world one object at a time, and the objects of an area that was left behind
  go away over several frames (SpreadPurge=1), to reduce the stutter of moving through the map.
- HitchDetail=1 keeps the cause of small stutters in ArkhamSmooth.log.

NEW IN 0.3.9
- The fps limit no longer stops at 200: only the rule of 5% below the refresh rate of each monitor
  is left. On the test PC, a 240 Hz monitor did not follow 200 fps and the camera was not smooth.
  Copy the new ArkhamSmooth.ini too, because the old one has FpsCap=200.

NEW IN 0.3.8
- The low latency mode (LowLatency=1), gone in 0.3.7, is back.
- Smoothness test (SmoothTest=1): F9 changes the fps limit while you play, and ArkhamSmooth.log
  keeps the measures of each mode.

NEW IN 0.3.7
- Without the low latency mode, in this version only.
- Fixed the fps limit in very light menus, which 0.3.6 could exceed.

NEW IN 0.3.6
- Loading screens with a video: the game spent more than half of the time idle, waiting for the
  fps limit. Now it uses that time to load.
- The fps limit of the game itself is always off while the one of ArkhamSmooth is on.
- ArkhamSmooth.log no longer counts the loading video, at 30 pictures per second, as hitches.

NEW IN 0.3.5
- Fixed the borderless full screen: with DXVK, the driver still took the window for exclusive full
  screen, and Alt+Tab stayed slow.
- With NVIDIA cards, ArkhamSmooth.log says which G-Sync option is chosen in the control panel.

NEW IN 0.3.4
- Borderless full screen: the picture is in a window without borders that covers the monitor, and
  Alt+Tab does not change the screen mode. Keep full screen on in the launcher and the resolution
  equal to the monitor's. At another resolution the game uses normal full screen.
- G-Sync in a window: in the NVIDIA Control Panel, open "Set up G-SYNC" and choose the option for
  windowed and full screen mode.

NEW IN 0.3.3
- The driver may use exclusive full screen with DXVK, which G-Sync and FreeSync may need.
- With NVIDIA cards, ArkhamSmooth.log says if G-Sync is active during the game.

NEW IN 0.3.2
- Fixed a mistake of versions 0.3.0 and 0.3.1: trees, bushes and plants became clear before their
  model changed and only showed up close to the player.

NEW IN 0.3.1
- Small objects show up from much farther. The game hid each one by the size that it would have
  at 1280x720, and at 4K it appeared three times as large. Now the real resolution counts.
- DrawDistance and LodDistance go up to 1000, and 0 chooses by the processor.

NEW IN 0.3.0
- Objects show up at twice the distance, and small ones at half the size on the screen.
- Scenery and characters change to the simpler model at twice the distance.
- Sharp textures arrive at twice the distance, while there is memory for them.
- New PhysX cloth is prepared outside the game: it starts to move a few frames later.
- Areas that were left behind leave the world over several frames instead of one.
More objects on the screen ask more of the PC. On a weaker one, use DrawDistance=150 or 100, and LodDistance=100.

NEW IN 0.2.0
- Subtitles drawn with their own letters at the real size of the screen: sharp at 4K, without the
  dots that showed up below them. Alphabets that these letters lack use the original ones.
- The fps cap of the launcher is ignored.
- Fewer hitches: PhysX cloth is kept (the first time of each one is still prepared), memory
  cleaning on several cores, faster creation of shaders and signals between threads.

ADVANCED LAUNCHER
Resolution, MSAA, shadows, PhysX and the other options stay in the launcher. ArkhamSmooth.ini
decides these: VSync, mouse smoothing, texture memory and the distance of marks and
debris. The fps cap is the one of the launcher, unless you put another number in FpsCap.

IF SOMETHING GOES WRONG (in ArkhamSmooth.ini)
- An object flickers when it appears: AsyncPipelines=0
- Areas show up late:                 LoadSliceUs=0
- The fps dropped in open places:     DrawDistance=100 and LodDistance=100
- A wrong object seen from afar:      DrawDistance=100, then LodDistance=100
- Subtitles too large or too small:   SubtitleScale=80 or 130 (0 = original)
- Torn picture without G-Sync:        VSync=1
- Back to normal full screen:         BorderlessWindow=0
- The game does not open with DXVK:   Renderer=windows
- The game closes by itself: try      UnloadSliceUs=0, then ClothAhead=0, then GcThreads=0,
  then ClothCache=0, then FastEvents=0

UNINSTALL
Delete dinput8.dll, d3d9.dll, the ArkhamSmooth folder, ArkhamSmooth.ini, ArkhamSmooth.log and
README-LEIAME.txt, and put back the files kept in step 3. If you changed options inside the game
with the DLL installed, the game may have saved its values: check them in the launcher.

Unofficial fan project. d3d9.dll is a modified DXVK 3.2.1, by Philip Rebohle and contributors, under
the zlib licence in ArkhamSmooth\DXVK-LICENSE.txt. Do not report its problems to DXVK.
The letters of the subtitles come from Rokkitt, under the SIL Open Font License in
ArkhamSmooth\Rokkitt-OFL.txt.
