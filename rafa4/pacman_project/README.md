# PAC-MAN Console Edition — Versão Aprimorada

Jogo PAC-MAN em C com estruturas de dados acadêmicas e mecânicas novas.

## Estrutura da pasta

```
pacman_project/
├── pacman.h        ← Structs, constantes, protótipos
├── model.c         ← Lógica do jogo, IA, estruturas de dados
├── view.c          ← Renderização ANSI
├── controller.c    ← Loop principal, input, auto-play
├── Makefile        ← Build Linux/macOS/Windows
└── .vscode/
    ├── tasks.json          ← Ctrl+Shift+B para compilar
    └── c_cpp_properties.json ← IntelliSense
```

## Como compilar e rodar

### Linux / macOS (Terminal)
```bash
make
./pacman
```

### Windows (MinGW / Git Bash)
```bash
mingw32-make
pacman.exe
```

### VSCode (qualquer plataforma)
1. Abra a pasta `pacman_project/` no VSCode
2. `Ctrl+Shift+B` → selecione **"Build PAC-MAN"**
3. No terminal integrado: `./pacman` (Linux/macOS) ou `pacman.exe` (Windows)

Ou use a task **"Build & Run PAC-MAN"** para compilar e executar direto.

> **Windows**: precisa ter o MinGW instalado e `gcc` no PATH.  
> **Linux**: `sudo apt install gcc` se não tiver.  
> **macOS**: `xcode-select --install` para obter o gcc/clang.

## Controles
| Tecla | Ação |
|---|---|
| W A S D / Setas | Mover Pac-Man |
| P | Pausar / Continuar |
| M | Alternar auto-play → manual |
| Q | Sair |

## Novidades desta versão

### 🍒 Frutas Bônus
Aparecem no centro do labirinto 2x por nível. Cada nível tem uma fruta diferente (Cherry → Key), valendo de 100 a 5000 pts. Pisca antes de sumir.

### ⚡ Modo Frenezi
Coma 2+ power pellets em sequência rápida para ativar multiplicador de pontos (x2 até x4). Barra animada no topo do mapa mostra o tempo restante.

### 🔀 Modo Scatter
A cada ~50s os fantasmas fogem para seus cantos por 10s. Janela segura para coletar pellets.

### 👻 Blinky "Cruise Elroy"
Com menos de 20% dos pellets restantes, Blinky fica mais agressivo (modo original do arcade).

### 📊 Tela de Estatísticas
Aparece no Game Over: pellets %, fantasmas, frutas, mortes, tempo e grade S+/A/B/C/D.
