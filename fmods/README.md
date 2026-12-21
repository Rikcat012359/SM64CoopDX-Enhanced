# Force Mods (Fmods)

Coloque os Force Mods nesta pasta usando a mesma estrutura dos mods normais do SM64CoopDX:
- um arquivo `.lua`; ou
- uma pasta contendo `main.lua` e os arquivos necessários.

O jogo procura Fmods tanto na pasta gravável `fmods` do usuário quanto nesta pasta incluída no pacote. Eles ficam separados da lista normal de mods e usam o prefixo interno `fmods/` para evitar conflitos de nomes.

## Anim-Tester

Anim-Tester v1.2 é um mod de terceiros, criado por wibblus, e não é distribuído junto com este projeto. Coloque o conteúdo baixado da página oficial nesta pasta e use **Recarregar** no gerenciador Fmods para detectá-lo.

Página oficial: https://mods.sm64coopdx.com/mods/anim-tester.206/

For multiplayer features that must be synchronized with the host, the host must also install and enable the same mod. A client-only Fmod can load locally, but it cannot add server-side Lua handlers to a host that does not have that mod.
