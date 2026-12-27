// Written next to the DLL as ArkhamSmooth.ini when that file does not exist. The same text is
// in package/ArkhamSmooth.ini.
static const char kDefaultIni[] = R"INI(; ArkhamSmooth para Batman: Arkham Asylum GOTY
; Apague este arquivo para voltar aos valores padrao. / Delete this file to restore the defaults.
; Tudo aqui vale a partir da proxima vez que o jogo abrir. / Changes apply the next time the game starts.

[Main]
; --- Shaders ---
; PT: Prepara todos os shaders antes do jogo abrir, na primeira vez e depois de atualizar o driver de video
; EN: Prepares all shaders before the game opens, the first time and after a video driver update
Precompile=1
; PT: O que ainda faltar e montado em segundo plano: o objeto surge alguns quadros depois, sem travar
; EN: Anything still missing is built in the background: the object shows a few frames later, without a freeze
AsyncPipelines=1
; PT: auto = DXVK, ou o DirectX do Windows se a placa nao aceitar o DXVK. Tambem: dxvk, windows
; EN: auto = DXVK, or the DirectX of Windows if the video card cannot run DXVK. Also: dxvk, windows
Renderer=auto

; --- Legendas / Subtitles ---
; PT: Tamanho das legendas em porcentagem. 100 = a mesma proporcao da tela que em 1280x720, em
;     qualquer resolucao. 130 = 30% maiores. 0 = tamanho original do jogo
; EN: Subtitle size in percent. 100 = the same share of the screen as at 1280x720, at any
;     resolution. 130 = 30% larger. 0 = the game's original size
SubtitleScale=100

; --- Limite de fps / Frame rate cap ---
; PT: 0 = sem limite nosso: vale o que voce escolheu no launcher, com o limitador do proprio jogo.
;     Outro numero liga o nosso limite no lugar dele, ate esse fps. 1000 = so o monitor decide
; EN: 0 = no cap of ours: what you chose in the launcher counts, with the game's own limiter.
;     Another number uses our cap instead, up to that frame rate. 1000 = only the monitor decides
FpsCap=0
; PT: 1 = o limite e de outro programa, como o RivaTuner: desliga o do launcher e o nosso. Escolha o
;     valor no programa. Sem ele aberto, o jogo fica sem limite
; EN: 1 = another program, such as RivaTuner, limits the frame rate: turns off the launcher's limit
;     and ours. Choose the value there. Without that program the game has no limit
ExternalLimiter=0
; PT: So com o nosso limite: quantos por cento abaixo dos Hz do monitor ele fica, para o G-Sync ou
;     FreeSync nao sair da faixa. Acompanha sozinho a troca de monitor ou de Hz. 0 = ignora o monitor
; EN: Only with our cap: how many percent below the monitor's refresh rate it stays, so that G-Sync
;     or FreeSync stays in range. Follows a change of monitor by itself. 0 = ignores the monitor
VrrMargin=5
; PT: Deixa o driver usar a tela cheia exclusiva com o DXVK, que o G-Sync e o FreeSync podem exigir.
;     0 = desligado, se a tela ficar preta. So vale com BorderlessWindow=0
; EN: Lets the driver use exclusive full screen with DXVK, which G-Sync and FreeSync may need.
;     0 = off, if the screen turns black. Only counts with BorderlessWindow=0
ExclusiveFullscreen=1
; PT: Tela cheia em janela: com o jogo em tela cheia no launcher, a imagem fica numa janela sem
;     bordas que cobre o monitor, e o Alt+Tab e imediato. Vale quando a resolucao do jogo e a do
;     monitor. Para o G-Sync, marque no Painel NVIDIA "janela e tela cheia". 0 = tela cheia comum
; EN: Borderless full screen: with full screen on in the launcher, the picture is in a window
;     without borders that covers the monitor, and Alt+Tab is instant. Used when the game runs at
;     the monitor's resolution. For G-Sync, choose "windowed and full screen mode" in the NVIDIA
;     Control Panel. 0 = normal full screen
BorderlessWindow=1
; PT: Iguala o intervalo entre os quadros na saida para a tela (so com o nosso limite, a partir de 115 fps)
; EN: Evens out the time between frames on their way to the screen (only with our cap, from 115 fps on)
EvenFrames=1
; PT: 0 = VSync do jogo sempre desligado, 1 = vale a opcao do launcher
; EN: 0 = the game's VSync is always off, 1 = the launcher's option counts
VSync=0

; --- Controles / Controls ---
; PT: Tira o quadro que o jogo deixa na fila entre o comando e a imagem, enquanto o PC tiver folga
; EN: Removes the frame that the game keeps waiting between the controls and the picture, while
;     the PC has time to spare
LowLatency=1
; PT: Desliga a suavizacao do mouse, que atrasa a camera. A sensibilidade nao muda
; EN: Turns off mouse smoothing, which delays the camera. The sensitivity stays the same
DirectMouse=1
; PT: Evita a pausa de procurar controles desconectados
; EN: Avoids the pause of looking for controllers that are not connected
GamepadFix=1

; --- Imagem / Picture ---
; PT: Distancia em que os objetos aparecem, em porcentagem da original, de 100 a 1000. 0 = pelo
;     processador: 400 com 12 threads ou mais, 300 com 8, 200 com menos. Se o fps cair, diminua
; EN: Distance at which objects show up, in percent of the original, from 100 to 1000. 0 = by the
;     processor: 400 with 12 threads or more, 300 with 8, 200 with fewer. If the fps drops, lower it
DrawDistance=0
; PT: Distancia em que cenario e personagens trocam para um modelo mais simples, em porcentagem.
;     0 = pelo processador: 300, 250 ou 200
; EN: Distance at which scenery and characters change to a simpler model, in percent.
;     0 = by the processor: 300, 250 or 200
LodDistance=0

; --- Streaming ---
; PT: Tempo por quadro para o jogo carregar areas, em microssegundos, a 200 fps. Cresce com o quadro
;     ate os 5000 do jogo. 0 = desliga
; EN: Time per frame for the game to load areas, in microseconds, at 200 fps. Grows with the frame
;     time up to the game's own 5000. 0 = off
LoadSliceUs=2000
; PT: Tempo por quadro para tirar do mundo uma area que ficou para tras, em microssegundos. 0 = tudo
;     de uma vez, como no jogo original
; EN: Time per frame to take an area that was left behind out of the world, in microseconds.
;     0 = all at once, as in the original game
UnloadSliceUs=1000
; PT: Espalha por varios quadros o descarte dos objetos de uma area que ficou para tras
; EN: Spreads the disposal of the objects of an area that was left behind over some frames
SpreadPurge=1
; PT: Le os arquivos do jogo para a RAM em segundo plano, ate este limite em MB e metade da RAM livre
; EN: Reads the game's files into RAM in the background, up to this limit in MB and half of the free RAM
Prefetch=1
PrefetchMaxMB=16000
; PT: Reaproveita blocos grandes de memoria em vez de pedir e devolver ao Windows
; EN: Reuses large blocks of memory instead of asking Windows for them again
MemoryCache=1
MemoryCacheMB=128

; --- Processador / Processor ---
; PT: Impede o jogo de se prender a poucos nucleos e prefere o grupo de nucleos com mais cache
; EN: Keeps the game from tying itself to a few cores and prefers the group of cores with more cache
AffinityFix=1
; PT: Avisos entre as threads do jogo sem passar pelo Windows
; EN: Signals between the game's threads without going through Windows
FastEvents=1
; PT: Threads que procuram os objetos em uso quando o jogo limpa a memoria, no maximo metade das do
;     processador. As primeiras limpezas sao conferidas pela busca do jogo. 0 = so a do jogo
; EN: Threads that look for the objects in use when the game cleans its memory, at most half of the
;     processor's. The game's own search checks the first times. 0 = only the game's
GcThreads=4
; PT: Guarda os tecidos do PhysX ja preparados, em vez de preparar de novo cada vez que aparecem
; EN: Keeps the cloth of PhysX once it is prepared, instead of preparing it each time it shows up
ClothCache=1
; PT: Prepara fora do jogo os tecidos que aparecem pela primeira vez: eles comecam a balancar alguns
;     quadros depois, sem travar
; EN: Prepares outside the game the cloth that shows up for the first time: it starts to move a few
;     frames later, without a freeze
ClothAhead=1
OwnCores=0

; PT: Grava ArkhamSmooth.log com os engasgos e a causa provavel de cada um
; EN: Writes ArkhamSmooth.log with each stutter and its probable cause
Log=1
; PT: Teste para quando a imagem nao parece fluida. Com 1, a tecla F9 troca o limite de fps durante
;     o jogo (1 bipe = normal, 2 = sem o nosso limite, 3 = 120) e o registro guarda as medidas
; EN: A test for a picture that does not feel smooth. With 1, the F9 key changes the fps limit while
;     you play (1 beep = normal, 2 = without our limit, 3 = 120) and the log keeps the measures
SmoothTest=0
; PT: Guarda no registro onde o jogo estava em cada engasgo pequeno, a partir de um quadro e meio.
;     So para achar a causa: usa cerca de 2% do processador e deixa o registro grande
; EN: Keeps in the log where the game was in each small stutter, from one frame and a half on. Only
;     to find the cause: it uses about 2% of the processor and makes the log large
HitchDetail=0

; PT: Tudo abaixo substitui valores do BmEngine.ini na memoria. Resolucao, MSAA, sombras, PhysX e as
;     demais opcoes graficas continuam no Advanced Launcher.
; EN: Everything below replaces values of BmEngine.ini in memory. Resolution, MSAA, shadows, PhysX
;     and the other graphics options stay in the Advanced Launcher.

; PT: Cria os shaders junto com a area, e nao quando o objeto aparece
; EN: Creates the shaders with the area, not when the object shows up
[Override:Engine.ISVHacks]
bInitializeShadersOnDemand=False

; PT: Memoria para texturas em MB, no maximo 2047. Baixa sozinha em placas com pouca memoria
; EN: Memory for textures in MB, 2047 at most. Lowers itself on video cards with little memory
[Override:TextureStreaming]
PoolSize=1536
; PT: Quanto menor, mais cedo chegam as texturas nitidas, enquanto a memoria acima der. O jogo usa 0.5
; EN: The lower, the earlier the sharp textures arrive, while the memory above allows it. The game uses 0.5
MinFudgeFactor=0.25

; PT: Marcas e pedacos de cenario continuam visiveis ate o dobro da distancia
; EN: Marks and pieces of scenery stay visible up to twice the distance
[Override:SystemSettings]
DecalCullDistanceScale=2.000000
FractureCullDistanceScale=2.000000

; PT: Intervalo da limpeza periodica de memoria, em segundos
; EN: Time between the periodic memory clean-ups, in seconds
[Override:Engine.Engine]
TimeBetweenPurgingPendingKillObjects=300
)INI";
