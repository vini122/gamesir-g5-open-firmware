# Release v0.42 - firmware aberto GameSir G5

Primeira release pronta: imagem completa (SoftDevice S132 + aplicativo
0.42 + bootloader livre), pacote DFU assinado e hashes. Primeira
instalacao exige abrir o controle e SWD (APPROTECT impede backup do
original); atualizacoes seguintes por DFU Bluetooth, sem abrir e sem
trava de rollback. Settings vazio na imagem completa: primeiro ligar
anuncia Gamesir-G5-DFU, instale o g5_app_dfu_042.zip por DFU.
Conhecido: B+ ainda pode derrubar em alguns aparelhos (evidencia de
hardware/flex); modo PlayStation via BLE/HoG sem rumble/lightbar/gyro.
