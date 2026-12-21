# Force Mods (Fmods)

Coloque os Force Mods nesta pasta usando a mesma estrutura dos mods normais do SM64CoopDX:
- um arquivo `.lua`; ou
- uma pasta contendo `main.lua` e os arquivos necessários.

O jogo procura Fmods tanto na pasta gravável `fmods` do usuário quanto nesta pasta incluída no pacote. Eles ficam separados da lista normal de mods e usam o prefixo interno `fmods/` para evitar conflitos de nomes.

## Execução local

Os Fmods são carregados localmente por cada instalação. O jogador pode ativá-los durante a partida em **Opções → Outros → Fmods → Aplicar**. O host não precisa baixar nem ativar o Fmod para que o cliente execute seus scripts locais.

Fmods são independentes da lista de mods enviada pelo host: seus arquivos não são enviados aos outros jogadores e seus pacotes Lua/sincronizações de tabela não são transmitidos pelo protocolo normal. Portanto, recursos locais como HUD, comandos e controles podem funcionar sem o host instalar o Fmod. Para outros jogadores verem os mesmos efeitos, cada cliente precisa ter uma cópia compatível do Fmod.

Um Fmod que depende de estado compartilhado, objetos sincronizados, comportamentos personalizados ou lógica executada no servidor pode precisar estar instalado em todos os clientes. Desativar um Fmod que já foi carregado não descarrega seus hooks durante a partida; a desativação passa a valer na próxima partida.

## Anim-Tester

Anim-Tester v1.2 é um mod de terceiros, criado por wibblus, e não é distribuído junto com este projeto. Coloque o conteúdo baixado da página oficial nesta pasta e use **Recarregar** no gerenciador Fmods para detectá-lo.

Página oficial: https://mods.sm64coopdx.com/mods/anim-tester.206/
