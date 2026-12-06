# Deco IA — auto deco com a Gemini para Geometry Dash

Mod para o editor de níveis (Windows 64 bits, via Geode). Você seleciona a estrutura, escreve o estilo que quer, a **Gemini** desenha como a estrutura ficaria decorada, você vê a prévia e, se gostar, o mod recria a imagem em **blocos coloridos + triggers de cor**, tudo na **camada 50**.

## Como funciona (resumo)

1. Você seleciona a estrutura no editor (blocos, rampas, espinhos, serras) e clica em **Deco IA**.
2. O mod "fotografa" só essa estrutura (silhuetas cinza sobre fundo magenta chapado) e manda para a Gemini junto com o seu texto.
3. A Gemini devolve a imagem decorada. O mod mostra a **prévia** (imagem da IA × resultado em objetos).
4. Você escolhe quantos objetos (de 100 a 5000), quantas cores (4 a 32) e se a decoração fica atrás ou por cima dos blocos.
5. Em **Aplicar**, o mod cria os objetos: cada pedaço de cor vira um bloco esticado, e cada cor vira um trigger de cor.

### Como o mod obriga a Gemini a decorar SÓ a estrutura

A Gemini costuma decorar o cenário inteiro. Por isso são três travas:

1. **No pedido:** a foto enviada é a estrutura em cinza sobre magenta liso (#FF00FF), e o texto manda manter tudo que não é estrutura exatamente magenta (sem céu, chão, névoa, moldura).
2. **Na resposta:** tudo que voltar da cor magenta é descartado.
3. **Por posição:** mesmo que a IA pinte algo longe, tudo que estiver além do **alcance** (1 a 8 blocos ao redor da estrutura, você escolhe) é descartado.

### Regras que o mod segue

- Tudo é criado na camada **50** do editor (dá para subir nas configurações, nunca descer).
- **No Touch** ligado em todos os objetos.
- Só cria blocos de cor e **triggers de cor**. Nenhum outro tipo de trigger.
- Só decora blocos, rampas, espinhos e serras (outros objetos selecionados são ignorados na hora de "fotografar").

---

## Parte 1 — Compilar o mod (pelo GitHub, sem instalar nada no PC)

> Você só precisa de um navegador. A compilação roda nos servidores do GitHub, de graça.

### 1.1 Descompacte o .zip

Clique com o botão direito no arquivo `.zip` → **Extrair tudo**. Dentro da pasta vão aparecer: `.github`, `src`, `CMakeLists.txt`, `mod.json`, `about.md`, `changelog.md`, `README.md` e `.gitignore`.

### 1.2 Crie um repositório novo no GitHub

1. Entre em <https://github.com> e faça login.
2. Clique no **+** (canto superior direito) → **New repository**.
3. **Repository name:** `autodeco-ia` (pode ser outro nome).
4. Deixe **Public** (a compilação é grátis em repositório público).
5. **Não** marque "Add a README file".
6. Clique em **Create repository**.

### 1.3 Envie os arquivos

1. Na página do repositório vazio, clique em **uploading an existing file** (link no meio da página).
2. Abra a pasta que você extraiu, selecione **todo o conteúdo** (`Ctrl + A`) e **arraste para a página do GitHub**. Arraste o *conteúdo* da pasta, não a pasta em si, para que `mod.json` e `src` fiquem na raiz do repositório.
3. Espere terminar o envio. Confira na lista se aparecem `.github`, `src`, `mod.json`, `CMakeLists.txt`.
4. Clique em **Commit changes** (botão verde, lá embaixo).

**Se a pasta `.github` não subir** (acontece em alguns navegadores):

1. Na página do repositório, clique em **Add file → Create new file**.
2. No campo do nome, digite exatamente `.github/workflows/build.yml` (ao digitar as barras `/`, o GitHub cria as pastas sozinho).
3. Abra o arquivo `build.yml` do .zip no Bloco de Notas, copie tudo e cole na caixa grande.
4. Clique em **Commit changes**.

### 1.4 Acompanhe a compilação

1. Clique na aba **Actions** (menu do topo do repositório).
2. Se aparecer um aviso pedindo para habilitar workflows, clique no botão verde para aceitar.
3. A compilação **começa sozinha** ao enviar os arquivos. Aparece uma linha "Compilar o mod" com um círculo amarelo girando. A primeira vez leva de **5 a 15 minutos**.
4. Se não começou: clique em **Compilar o mod** (lado esquerdo) → **Run workflow** → **Run workflow**.
5. Quando ficar com um ✔ **verde**, a compilação deu certo.
6. Clique nessa execução, role até o final da página até a seção **Artifacts** e clique em **Deco-IA-Windows** para baixar um .zip.
7. Extraia esse .zip: dentro está o arquivo **`mimi-beepboop.autodeco-ia.geode`**. Esse é o mod.

**Se ficar com ✖ vermelho:** clique na execução → clique em **Windows 64 bits** → abra o passo **Compilar o mod** → copie as linhas que contêm `error` (e as 2 ou 3 linhas em volta) e me mande. Eu corrijo e você envia a versão nova do mesmo jeito (o GitHub compila de novo sozinho).

---

## Parte 2 — Instalar no jogo

1. Abra a pasta do jogo: na Steam, clique com o botão direito em **Geometry Dash → Gerenciar → Procurar arquivos locais**.
2. Entre em `geode` → `mods` e coloque lá o arquivo `mimi-beepboop.autodeco-ia.geode`.
3. Abra o Geometry Dash. No menu principal clique no botão do **Geode** → **Mods**: o **Deco IA** deve estar na lista, ativado.

> Se aparecer aviso de que o mod precisa de outra versão do Geode, atualize o Geode (ele avisa no menu) ou me mande uma foto do aviso.

---

## Parte 3 — Chave da Gemini

Você pode colar a chave de dois jeitos (os dois guardam no mesmo lugar):

- **Na janela do mod**, no campo "Chave da API da Gemini" (é o jeito mais rápido; a chave aparece como bolinhas).
- **Nas configurações:** Geode → Mods → **Deco IA** → engrenagem → **Chave da API da Gemini**.

A chave fica salva só no seu computador (dados do Geode). Ela **não** vai para o repositório. Não compartilhe a chave com ninguém.

> Para ver ou criar chaves: Google AI Studio (aistudio.google.com/apikey).

---

## Parte 4 — Usando no editor

1. Abra o editor do seu nível.
2. **Selecione só a estrutura** (blocos, rampas, espinhos, serras). Dica: trechos de 40 a 100 blocos de largura dão mais detalhe. Estruturas maiores que 160 blocos são recusadas: selecione um pedaço por vez.
3. Clique no botão **Deco IA** no topo do editor.
4. Preencha a janela:
   - **Estilo da decoração**, por exemplo: `ruinas antigas com neon roxo, musgo e correntes` ou `fabrica industrial enferrujada com canos e luzes amarelas`.
   - **Chave da API** (se ainda não colou).
   - **Alcance da decoração:** quantos blocos para fora da estrutura a decoração pode ir (1 a 8). Alcance menor = mais "colado" na estrutura.
5. Clique em **Gerar previa** e espere de 10 a 60 segundos.
6. Na **prévia**: à esquerda a imagem da Gemini, à direita como vai ficar em objetos. Ajuste com as setinhas `<` `>`:
   - **Objetos:** 100, 250, 500, 1000, 1500, 2000, 3000, 4000 ou 5000. Mais objetos = mais fiel (e mais pesado para o nível).
   - **Cores:** 4, 6, 8, 12, 16, 24 ou 32. Cada cor vira um trigger de cor.
   - **Trocar** (modo): decoração **atrás** dos blocos (padrão, mais seguro para ver o layout) ou **por cima** dos blocos.
7. Se gostou, clique em **Aplicar**. Se não, **Gerar de novo** (cada geração é um novo pedido para a Gemini).

**Para desfazer:** use `Ctrl + Z` no editor. Se não desfizer tudo, selecione a camada 50 e apague.

**Cores no editor:** as cores vêm de triggers de cor, que só "rodam" quando o jogo roda. Se os objetos aparecerem sem cor no editor, faça um **Playtest** para ver as cores. Os triggers ficam 800 unidades à esquerda da estrutura (ou no começo do nível).

**Canais de cor:** cada aplicação usa um bloco de canais seguidos a partir do 900 (por exemplo 900–915). A próxima aplicação continua do canal seguinte, para uma decoração não mudar as cores da outra. Quando chega ao 999, volta ao começo.

---

## Configurações do mod

| Configuração | O que faz | Padrão |
|---|---|---|
| Chave da API da Gemini | Sua chave (começa com `AIza`). | vazio |
| Modelo de imagem | Nome do modelo da Gemini. Se der erro 404, troque (ex.: `gemini-nano-banana-2.1`, `gemini-3-pro-image`). | `gemini-3.1-flash-image` |
| ID do objeto usado como pixel | Qual bloco quadrado vira cada retângulo de decoração. | `1` (bloco básico) |
| Tamanho do objeto | Largura do objeto com escala 1, em unidades. | `30` |
| Camada do editor | Camada onde tudo é criado (mínimo 50). | `50` |
| Primeiro canal de cor | Onde começa o bloco de canais de cor usados pelos triggers. | `900` |
| Capturar o formato real dos objetos | Ligado: a IA recebe o desenho real (rampas, espinhos, serras). Desligado: recebe caixas retangulares. | ligado |

---

## Problemas comuns

| O que aparece | O que fazer |
|---|---|
| "A Gemini negou o acesso" (401/403) | Confira se colou a chave inteira e se ela pode gerar imagens. |
| "Limite de uso ou cota atingido" (429) | Geração de imagem pode exigir conta Google com faturamento ativo. Espere um pouco ou confira a cota no Google AI Studio. |
| "Modelo ... não encontrado" (404) | Troque o **Modelo de imagem** nas configurações. |
| "A Gemini respondeu só com texto" | Tente de novo ou reescreva o pedido de outro jeito. |
| A IA decorou o cenário todo | O mod já descarta o que está fora do alcance. Diminua o **alcance** e descreva só a decoração da estrutura ("detalhes presos nas bordas dos blocos"). |
| A decoração ficou "quadrada demais" | Aumente o limite de **objetos** e/ou de **cores** na prévia. |
| Objetos com bordas pretas ou aparência de bloco | O ID `1` é o bloco básico com contorno. Teste outro ID de bloco quadrado liso nas configurações (eu não consegui confirmar qual ID é o melhor, então me conte o que funcionou). |
| Botão **Deco IA** não aparece | Confira se o mod está ativado em Geode → Mods. |
| O jogo fechou | Abra a pasta `geode\logs` dentro da pasta do jogo e me mande o log mais recente. |

---

## Avisos honestos

- Eu consegui testar **fora do jogo** toda a lógica de conversão (cores, retângulos, limite de objetos, PNG, JSON da Gemini, texto dos objetos). Não consegui rodar dentro do Geometry Dash nem compilar com o Geode neste ambiente. Por isso a primeira compilação pode apontar algum nome de função diferente do Geode: se acontecer, me mande o erro que eu ajusto.
- Cada geração é um pedido para a Google (pode ter custo na sua conta). A imagem da estrutura (cinza) e o seu texto são enviados para a Google.
- A imagem da IA é só uma referência: o mod a reproduz com retângulos coloridos, então detalhes finos viram blocos. Quanto maior o limite de objetos, mais fiel.

## Arquivos do projeto

- `src/core.hpp` — a lógica pura (conversão de imagem em retângulos, PNG, JSON, pedido da Gemini, texto dos objetos).
- `src/capture.cpp` — lê a seleção do editor e "fotografa" a estrutura.
- `src/popups.cpp` — as duas janelas (pedido e prévia/aplicar).
- `src/session.hpp` — escolhas do usuário entre as janelas.
- `src/main.cpp` — o botão no editor.
- `mod.json` — nome, versão e configurações do mod.
- `.github/workflows/build.yml` — receita da compilação automática.
