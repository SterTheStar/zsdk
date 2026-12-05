# 13 Zeeboids

O Zeebo tem um avatar de sistema, o Zeeboid, criado no app Zeeboids e usado pelos jogos da Tectoy (Foot Camp, Zeebo Extreme...). O app grava os Zeeboids do console numa pasta compartilhada, `fs:/zeeboiddata/`, que qualquer jogo pode ler: um banco SQLite com a lista de Zeeboids e, para cada um, a cabeça já pronta (malha + textura do rosto composto). O módulo `zsdk::zeeboid` lê esses dados. Com ele, o jogo mostra o apelido do jogador e encaixa a cabeça do Zeeboid num corpo próprio, do mesmo jeito que os jogos originais fazem.

Para montar o avatar inteiro (corpo animado, uniforme, ou um avatar padrão quando o console não tem Zeeboids), o módulo também lê as peças do próprio app Zeeboids, extraídas por `tools/zeeboid_extract.py` a partir da cópia do app de cada usuário.

A leitura de `fs:/zeeboiddata` foi testada num console real. A SDK não traz nenhum asset do Zeeboids: os dados lidos são os que o usuário criou no próprio console.

## Visão rápida

| Símbolo | O que faz |
| :--- | :--- |
| `ZeeboidDb` | Lê `zeeboid.db` e lista os Zeeboids do console (slot, `lid`, apelido, gênero, uniforme, pasta) |
| `ZeeboidDb::BuildPath` | Monta `<base>/NN/<arquivo>` de um Zeeboid |
| `ParseHeadM3g` | Lê `head00.m3g`/`head01.m3g`: posições + UV e índices de triângulos |
| `DecodeFaceDds` | Lê `texture.dds` (RGB565 sem compressão) para pixels prontos para `TextureFormat::RGB565`, na ordem do arquivo |
| `SqliteReader` | Leitor SQLite 3 mínimo, só leitura, sobre um buffer em memória (C++ apenas) |
| `PartLibrary` | Peças extraídas: corpos animados, cabeças, narizes, cabelos, uniformes e rosto composto |
| `BodyMesh`, `HeadPose`, `HeadAnchorMatrix` | Frames do corpo e a pose da âncora da cabeça em cada frame |
| `ParseZtx`, `DecodeZtx`, `HalveRgb565` | Texturas ATC (`.ztx`) decodificadas em software, e redução pela metade |

Nada do módulo aloca além dos arquivos lidos: o banco é lido inteiro com `FileSystem::ReadAllBytes`, analisado e liberado em `Load`, e os leitores escrevem em arrays do chamador. A exceção é `PartLibrary`, que mantém os arquivos de malha em memória enquanto existir (cerca de 3 MB, quase tudo nos dois corpos).

## Pré-requisitos

- Um `zsdk::fs::FileSystem` inicializado (o mesmo de [07 Filesystem e savegame](./07_filesystem_e_savegame.md)).
- No Zeebo, nenhuma permissão extra além de `PL_FILE`: a pasta `fs:/zeeboiddata/` é de leitura pública.
- No Windows, uma cópia da pasta em `zeeboiddata/` no diretório de trabalho (por exemplo, a do emulador). Sem ela, `Load` devolve `Result::NotFound`, o mesmo que um console sem Zeeboids.

## Conceitos

### A pasta compartilhada

```text
fs:/zeeboiddata/
  zeeboid.db          banco SQLite: tabelas slots, zeeboids, zeeboid_body...
  NN/                 uma pasta por Zeeboid
    head00.m3g        cabeça + cabelo + nariz (LOD alto)
    head01.m3g        a mesma cabeça, LOD baixo
    texture.dds       rosto composto, RGB565 256x256
    ...               outros arquivos do app (snap.dds, óculos, OBJ)
```

`NN` é o `lid` do Zeeboid com dois dígitos. Se a pasta do `lid` não tiver `head00.m3g`, `Load` tenta `slot + 1`, e `ZeeboidEntry::folder` guarda a pasta que valeu.

### O que o banco informa

| Campo | Origem | Uso |
| :--- | :--- | :--- |
| `slot` | `slots.slot` | ordem dos Zeeboids no app (a lista sai ordenada por slot) |
| `lid` | `slots.lid` | id local, chave das outras tabelas |
| `nickname` | `zeeboids.nickname` | apelido em UTF-8, cortado em 23 bytes sem partir caractere |
| `female` | `zeeboids.gender == 0` | escolher o corpo |
| `uniformId` | `zeeboid_body.uniform_id` | cor/uniforme escolhido no app |

### A cabeça pronta

O app exporta a cabeça já montada. O corpo, com as animações, é de cada jogo. `head00.m3g` usa a variante "Crazyball Engine" do M3G (JSR184): a seção de header tem tamanhos fora do padrão, o objeto Mesh tem um byte extra, e o objeto 27 traz índices de lista de triângulos no lugar do `TriangleStripArray`. `ParseHeadM3g` lê a primeira Mesh, aplica escala e bias de posição e de UV e junta os três submeshes (cabeça, cabelo e nariz) numa lista só. Os três usam a mesma textura, o `texture.dds`.

Convenções da cabeça:

- **Espaço da cabeça:** y de 0 (pescoço) até cerca de 0.9 (topo do cabelo), x entre ±0.42, frente para −Z. M3G e GL usam o mesmo sistema (destro, y para cima).
- **Textura de baixo para cima:** a primeira linha do `texture.dds` é `v = 0`, como no GL. Envie os pixels como saem de `DecodeFaceDds` e use os UVs sem inverter nada.
- **Sem normais e sem material:** o sombreamento já vem pintado na textura. Desenhe sem iluminação, com `GL_MODULATE` e cor branca.

### O encaixe no corpo

A cabeça é desenhada no espaço de um nó-âncora no pescoço do corpo. Os corpos do próprio app Zeeboids têm 1.0 de altura, pés em y = 0 e frente para −Z, e a âncora fica em `(0, 0.952, −0.012)` em repouso; cada keyframe da animação move e gira essa âncora. Um jogo com corpos próprios só precisa seguir o mesmo contrato:

```text
desenhar corpo[f]
push; translate(âncora.pos[f]); rotate(âncora.quat[f]); desenhar cabeça; pop
```

## Uso passo a passo

### Listar os Zeeboids

```cpp
#include "zsdk/zeeboid/zeeboid_db.hpp"

zsdk::zeeboid::ZeeboidDb db;
if (zsdk::Succeeded(db.Load(fs))) {
    for (uint32_t i = 0; i < db.GetCount(); ++i) {
        const zsdk::zeeboid::ZeeboidEntry* e = db.GetEntry(i);
        ZSDK_LOG_INFO("ZEEBOID", "slot %u: %s", e->slot, e->nickname);
    }
}
```

### Carregar cabeça e rosto

```cpp
#include "zsdk/zeeboid/baked_head.hpp"

static zsdk::zeeboid::Vertex verts[zsdk::zeeboid::kHeadMaxVertices];
static uint16_t indices[zsdk::zeeboid::kHeadMaxIndices];
static uint16_t face[256 * 256];

char path[zsdk::zeeboid::kZeeboidPathLength];
void* buf = nullptr;
uint32_t size = 0, nv = 0, ni = 0, w = 0, h = 0;

db.BuildPath(i, "head00.m3g", path, sizeof(path));
if (zsdk::Succeeded(fs.ReadAllBytes(path, &buf, size))) {
    zsdk::zeeboid::ParseHeadM3g(buf, size, verts, zsdk::zeeboid::kHeadMaxVertices,
                                indices, zsdk::zeeboid::kHeadMaxIndices, nv, ni);
    zsdk::fs::FileSystem::FreeBuffer(buf);
}

db.BuildPath(i, "texture.dds", path, sizeof(path));
if (zsdk::Succeeded(fs.ReadAllBytes(path, &buf, size))) {
    zsdk::zeeboid::DecodeFaceDds(buf, size, face, 256 * 256, w, h);
    zsdk::fs::FileSystem::FreeBuffer(buf);
    // texture.Create(w, h, zsdk::graphics::TextureFormat::RGB565, face, ...)
}
```

Copie `verts` para o formato de vértice do seu renderer (`VertexP3C4U2` com cor branca, por exemplo) e desenhe `ni / 3` triângulos sem iluminação.

### Rust

```rust
use zsdk::zeeboid::{self, ZeeboidDb, Vertex};

let mut db = ZeeboidDb::new()?;
if db.load(&mut fs).is_ok() {
    for i in 0..db.count() {
        let e = db.get(i).unwrap();
        let mut buf = [0u8; zeeboid::PATH_LEN];
        if let Some(path) = db.path(i, c"head00.m3g", &mut buf) {
            let data = fs.read_all_bytes(path)?;
            let (nv, ni) = zeeboid::parse_head(&data, &mut verts, &mut indices)?;
        }
    }
}
```

### Lua

```lua
local db = zsdk.zeeboid.new_db()
if db:load(fs) == 0 then
  for i = 0, db:count() - 1 do
    local e = db:get(i)
    print(e.slot, e.nickname, e.female)
    local positions, uvs, indices = zsdk.zeeboid.parse_head(fs:read_text(db:path(i, "head00.m3g")))
  end
end
```

## Avatar completo com as peças do app

O console só guarda a cabeça pronta de cada Zeeboid. O resto (os corpos com as 9 animações do editor, os 12 uniformes, as peças soltas da cabeça e as partes do rosto) fica dentro do app Zeeboids. A SDK não distribui essas peças, porque são da Tectoy. Cada usuário as extrai da própria cópia do app:

```powershell
python tools/zeeboid_extract.py Zeeboids.zip zeeboid
```

O script só usa a biblioteca padrão do Python. Ele aceita o `.zip` do app ou o `resources.pakz` e grava os arquivos compactos de [avatar_parts.hpp](../include/zsdk/zeeboid/avatar_parts.hpp): `.zga` para os corpos, `.zgm` para as peças e `tex/*.ztx` para as texturas ATC recortadas. Copie a pasta para o diretório do app e passe o caminho a `PartLibrary::Load`. A pasta `/zeeboid/` na raiz do repositório está no `.gitignore`.

### Desenhar um Zeeboid animado

```cpp
#include "zsdk/zeeboid/avatar_parts.hpp"

zsdk::zeeboid::PartLibrary parts;
if (zsdk::Failed(parts.Load(fs, "zeeboid"))) { /* sem peças: só cabeças prontas */ }

const zsdk::zeeboid::BodyMesh& body = parts.GetBody(entry.female != 0);
static zsdk::zeeboid::Vertex bodyVerts[640];
static uint16_t bodyIdx[2304];
body.CopyIndices(bodyIdx, 2304);

static uint16_t pixels[256 * 256];
parts.DecodeUniform(fs, entry.uniformId, pixels, 256 * 256);   // textura do corpo

// A cada frame:
zsdk::zeeboid::BodyAnim anim;
zsdk::zeeboid::HeadPose pose;
body.GetAnim(zsdk::zeeboid::kAnimIdle, anim);
body.UnpackFrame(anim, body.FrameAt(anim, timeMs), bodyVerts, 640, pose);
float head[16];
zsdk::zeeboid::HeadAnchorMatrix(pose, head);
// desenhar o corpo; push; multiplicar por head; desenhar a cabeça pronta; pop
```

Os corpos têm 608 vértices e 2250 índices. As animações rodam a 24 fps; a 0 é a de espera (59 frames).

### Avatar sem Zeeboid no console

Com as peças, dá para montar uma cabeça a partir de um `AvatarDesc` (os ids das tabelas `zeeboid_*`, ou `DefaultAvatarDesc()`):

| Peça | Malha | Textura | Cor (`glColor` com `GL_MODULATE`) |
| :--- | :--- | :--- | :--- |
| cabeça | `UnpackPart(PartKind::Head, desc.head)` | `ComposeFace(fs, desc)` | branco |
| nariz | `UnpackPart(PartKind::Nose, desc.nose)` | `DecodeTexture(fs, "skin")` | `SkinColor(desc.skin)` |
| cabelo | `UnpackPart(PartKind::Hair, desc.hair)` | `DecodeTexture(fs, "skin")` | `PaletteColor(desc.hairColor)` |

`ComposeFace` pinta olhos, íris, sobrancelhas e boca sobre o atlas de pele já tingido, como o app faz. As posições das peças do rosto foram ajustadas a olho, e os campos de posição, escala e rotação do banco ainda não são usados. Uma peça do rosto que falte é pulada.

## Referência da API

### C++ (`zsdk/zeeboid/`)

| Símbolo | Descrição |
| :--- | :--- |
| `ZeeboidDb::Load(fs)` | Tenta `fs:/zeeboiddata` e depois `zeeboiddata`; `NotFound` sem banco |
| `ZeeboidDb::LoadFrom(fs, baseDir)` | O mesmo a partir de outra pasta |
| `ZeeboidDb::Parse(data, size, baseDir)` | Só analisa um banco em memória (sem procurar pastas; `folder` = `lid`) |
| `ZeeboidDb::GetCount`, `GetEntry`, `GetBaseDir`, `BuildPath` | Consulta |
| `ParseHeadM3g(...)` | `NotSupported` para layout desconhecido, `OutOfMemory` se os arrays forem pequenos |
| `DecodeFaceDds(...)` | Aceita DDS RGB 16 bits com máscaras 5:6:5, até 2048x2048 |
| `SqliteReader::Open`, `FindTable`, `Scan`; `SqliteRecord::Get`, `GetInt`, `GetText`, `TextEquals` | Leitura genérica de tabelas |
| `kMaxZeeboids` (8), `kNicknameLength` (24), `kZeeboidPathLength` (64), `kHeadMaxVertices` (1024), `kHeadMaxIndices` (4096) | Limites |
| `PartLibrary::Load(fs, dir)`, `Unload`, `GetPartCount`, `UnpackPart`, `GetBody` | Peças extraídas; `NotFound` se não houver |
| `PartLibrary::DecodeTexture(fs, name)`, `DecodeUniform(fs, n)`, `ComposeFace(fs, desc)` | Texturas 256x256 RGB565 |
| `BodyMesh::GetAnim`, `FrameAt`, `CopyIndices`, `UnpackFrame` | Corpo e animações |
| `HeadAnchorMatrix`, `PaletteColor`, `SkinColor`, `DefaultAvatarDesc` | Auxiliares |
| `ParseZtx`, `ZtxTexel`, `DecodeZtx`, `HalveRgb565`, `PackRgb565`, `UnpackRgb565` | Texturas ATC e RGB565 |
| `StaticMeshCount`, `UnpackStaticMesh` | `.zgm` sobre um buffer |

### ABI C (`c/zsdk_c_zeeboid.h`)

| Função | Equivale a |
| :--- | :--- |
| `zsdk_zeeboid_db_create`, `zsdk_zeeboid_db_destroy` | handle de `ZeeboidDb` |
| `zsdk_zeeboid_db_load(db, fs)`, `zsdk_zeeboid_db_load_from(db, fs, base_dir)` | `Load`, `LoadFrom` |
| `zsdk_zeeboid_db_count`, `zsdk_zeeboid_db_get(db, i, &entry)` | `GetCount`, `GetEntry` |
| `zsdk_zeeboid_db_path(db, i, file, out, size)` | `BuildPath` |
| `zsdk_zeeboid_parse_head(...)` | `ParseHeadM3g` |
| `zsdk_zeeboid_decode_face(...)` | `DecodeFaceDds` |
| `zsdk_zeeboid_parts_create`, `_destroy`, `_load(parts, fs, dir)` | handle de `PartLibrary` |
| `zsdk_zeeboid_parts_count`, `_unpack` | `GetPartCount`, `UnpackPart` |
| `zsdk_zeeboid_parts_body_info`, `_body_indices`, `_anim_info`, `_body_frame(..., time_ms, ...)` | `BodyMesh` |
| `zsdk_zeeboid_parts_texture`, `_uniform`, `_compose_face` | texturas (recebem o `zsdk_fs_t*`) |
| `zsdk_zeeboid_default_desc`, `_palette_color`, `_skin_color`, `_head_matrix`, `_halve_rgb565` | auxiliares |

No Rust, o módulo é `zsdk::zeeboid` (`ZeeboidDb`, `Entry`, `parse_head`, `decode_face`, `PartLibrary`, `PartKind`, `AvatarDesc`, `head_matrix`...). No Lua, é `zsdk.zeeboid` (`new_db`, `parse_head`, `decode_face`, `load_parts`, `default_desc`, `palette_color`, `skin_color`, `head_matrix`, `halve_rgb565` e as constantes `PART_*`; o banco tem `load`, `count`, `get` e `path`, com índice a partir de 0, e as peças têm `count`, `unpack`, `body_info`, `body_indices`, `anim_info`, `body_frame`, `texture`, `uniform` e `compose_face`).

## Limites e armadilhas

- **Sempre tenha um avatar padrão.** O console pode não ter nenhum Zeeboid, e a pasta de um Zeeboid pode estar incompleta. Trate `NotFound` e qualquer falha de leitura como "use o padrão".
- **Leia uma vez, fora do frame.** O banco tem poucos KB, mas `head00.m3g` e `texture.dds` somam ~140 KB por Zeeboid. Carregue no menu ou numa tela de loading.
- **O rosto ocupa 128 KB em RGB565.** Para Zeeboids vistos de longe, reduza a textura (por exemplo, pela metade em cada eixo) antes de criar a textura, e use `head01.m3g`.
- **Linhas grandes do SQLite são puladas.** O leitor não segue páginas de overflow. As tabelas que a SDK lê têm linhas pequenas, mas outras tabelas do banco podem ter. As linhas puladas são contadas: `SqliteReader::Scan` devolve o total no parâmetro opcional `outSkipped` (0 quer dizer que a tabela foi lida inteira), e `ZeeboidDb` registra um aviso no log quando a lista pode estar incompleta. O teste `tests/sqlite_reader_test.cpp` fixa esse comportamento.
- **Decodificar ATC custa CPU.** `ComposeFace` e `DecodeTexture` decodificam texel a texel em software. Faça isso no loading, não durante o jogo.
- **Não distribua os arquivos.** As cabeças, rostos e peças do Zeeboids são conteúdo da Tectoy e do usuário. Leia do console e das peças extraídas pelo próprio usuário; não as copie para dentro de um `.mod` publicado nem para um repositório.

## Veja também

- [07 Filesystem e savegame](./07_filesystem_e_savegame.md): `FileSystem::ReadAllBytes` e os caminhos `fs:/`.
- [06 Gráficos 3D e 2D](./06_graficos_3d_e_2d.md): `Texture::Create` com `TextureFormat::RGB565` e `MeshBuffer`.
- [Bindings](../bindings/README.md): convenções da ABI C, Lua e Rust.
