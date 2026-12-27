ArkhamSmooth 0.3.15 for Linux (Proton) - unofficial fan project / projeto de fa, nao oficial
https://github.com/Vevo999/ArkhamAsylumSmooth---Shader-Stutter-and-Traversal-Stutter-Fix

=== ENGLISH ===

NOT YET TESTED WITH THE REAL GAME ON LINUX. In GE-Proton 11-20 the
game file loaded the mod and started to prepare the shaders, and a small test
program in place of the game passed. Please report how it runs.

INSTALL
1. Close the game. On the Steam Deck, switch to Desktop Mode.
2. In Steam: right-click the game > Properties > Compatibility, and choose
   Proton 11 or GE-Proton 11.
3. Under General > Launch Options, paste this line:
   WINEDLLOVERRIDES="dinput8,d3d9=n,b" %command%
4. Right-click the game > Manage > Browse local files, and open Binaries.
   If dinput8.dll or d3d9.dll already exist there, copy them
   somewhere safe first.
5. Extract everything in this zip into Binaries.
6. Turn off every other fps limiter: the Steam Deck frame limit, MangoHud, others.
7. Open the game. The first time, a window prepares all shaders. WAIT until it
   finishes; the game opens by itself.

SETTINGS (ArkhamSmooth.ini)
Steam Deck screen: VrrMargin=0 and FpsCap=60 (OLED: 90).
Strong video card: DrawDistance=0 and LodDistance=0 show objects from farther.

IF THE GAME DOES NOT OPEN
Delete d3d9.dll: the game then uses Proton's own one, without the
shader preparation. If it still does not open, uninstall.

UNINSTALL
Remove the launch option. Delete the ArkhamSmooth folder, ArkhamSmooth.ini,
ArkhamSmooth.log, README-LEIAME.txt, dinput8.dll and d3d9.dll, then
put back the files you saved in step 4.

=== PORTUGUES ===

AINDA NAO TESTADO COM O JOGO REAL NO LINUX. No GE-Proton 11-20, o executavel
do jogo carregou o mod e comecou a preparar os shaders, e um pequeno programa de
teste no lugar do jogo passou. Conte como ele roda.

INSTALAR
1. Feche o jogo. No Steam Deck, mude para o Modo Desktop.
2. Na Steam: botao direito no jogo > Propriedades > Compatibilidade, e escolha
   Proton 11 ou GE-Proton 11.
3. Em Geral > Opcoes de inicializacao, cole esta linha:
   WINEDLLOVERRIDES="dinput8,d3d9=n,b" %command%
4. Botao direito no jogo > Gerenciar > Ver arquivos locais, e abra
   Binaries. Se ja existirem dinput8.dll ou d3d9.dll ali,
   guarde uma copia antes.
5. Extraia tudo deste zip em Binaries.
6. Desligue qualquer outro limitador de fps: o do Steam Deck, MangoHud, outros.
7. Abra o jogo. Na primeira vez, uma janela prepara todos os shaders. ESPERE ela
   terminar; o jogo abre sozinho.

AJUSTES (ArkhamSmooth.ini)
Tela do Steam Deck: VrrMargin=0 e FpsCap=60 (OLED: 90).
Placa de video forte: DrawDistance=0 e LodDistance=0 mostram objetos de mais longe.

SE O JOGO NAO ABRIR
Apague d3d9.dll: o jogo passa a usar o do proprio Proton, sem a
preparacao dos shaders. Se ainda nao abrir, desinstale.

DESINSTALAR
Tire a opcao de inicializacao. Apague a pasta ArkhamSmooth, ArkhamSmooth.ini,
ArkhamSmooth.log, README-LEIAME.txt, dinput8.dll e d3d9.dll, e
devolva os arquivos guardados no passo 4.

---
d3d9.dll: MODIFIED DXVK 3.2.1 / DXVK 3.2.1 MODIFICADO.
DXVK: https://github.com/doitsujin/dxvk, license in / licenca em
ArkhamSmooth/DXVK-LICENSE.txt
Subtitle letters / Letras das legendas: Rokkitt, SIL Open Font License, ArkhamSmooth/Rokkitt-OFL.txt
