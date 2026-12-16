# AMF Encoder Plugin para DaVinci Resolve

Plugin de codificacao de video por hardware AMD para DaVinci Resolve no Linux.
A implementacao usa a API oficial Codec Plugin da Blackmagic Design e acessa o
AMD Advanced Media Framework (AMF) diretamente, sem usar FFmpeg como backend.

Versao em ingles: [English.md](English.md)

## Estado atual

| Codec no Resolve | Caminho de pixels | Containers anunciados |
| --- | --- | --- |
| H.264 AMF 8-bit 4:2:0 | NV12 para NV12 | MP4, MOV, MKV |
| H.265 AMF 8-bit 4:2:0 | UYVY 4:2:2 para NV12 4:2:0 | MP4, MOV |
| H.265 AMF 10-bit 4:2:0 | RGB16 ou YUV 10-bit para P010 | MP4, MOV |
| AV1 AMF 8-bit 4:2:0 | NV12 para NV12 | MP4, MOV, MKV |
| AV1 AMF 10-bit 4:2:0 | entrada 10-bit para P010 | MP4, MOV, MKV |

Este e somente um plugin de video. Audio AAC, FLAC ou PCM e tratado pelo
Resolve ou por outro plugin de audio.

## Arquitetura

O plugin usa AMD AMF diretamente. Ele inicializa um contexto AMF Vulkan e envia
surfaces NV12 ou P010 ao encoder da GPU. No HEVC, o plugin tambem gera o registro
`hvcC` e converte os pacotes para o formato esperado pelos muxers MP4/QuickTime.

O plugin nao usa nem linka FFmpeg. O runtime AMF (`libamfrt64.so.1`) e
carregado quando a exportacao comeca. Se ele faltar, o plugin ainda aparece no
Resolve e a exportacao mostra uma mensagem dizendo o que falta.

## Qualidade e desempenho

Os padroes foram escolhidos para exportacao, nao para streaming:

- **Controle de taxa:** Quality VBR (QVBR) e o padrao. O nivel de qualidade
  (1 a 51, menor e melhor, padrao 20) decide a qualidade e o bitrate maximo
  so limita os picos. Tambem existem High Quality VBR, High Quality CBR, VBR,
  CBR e QP constante.
- **Pre-analise e look-ahead:** ligados por padrao (16 quadros). O encoder olha
  os quadros seguintes para distribuir melhor os bits, detectar cortes de cena e
  aplicar quantizacao adaptativa espacial e temporal.
- **Preset:** High Quality por padrao.
- **Keyframes:** um a cada 5 segundos por padrao (1, 2, 5 ou 10 segundos).
- **B-frames no H.264:** ate 3 (padrao 2), com B-frames de referencia. A RX 7000
  (VCN 4) nao tem B-frames em HEVC nem em AV1, entao esses codecs usam so I/P.
- **H.264 High profile** e nivel escolhido pelo tamanho, quadros por segundo e
  bitrate. HEVC e AV1 tambem escolhem o nivel e o tier certos.
- **Cor:** primarias, transferencia, matriz e faixa da timeline vao para o
  bitstream (VUI/sequence header). HDR10 e HLG levam os metadados de
  mastering display e MaxCLL/MaxFALL quando o Resolve os fornece. A conversao
  RGB16 para P010 usa a matriz certa (BT.709, BT.601 ou BT.2020) com precisao
  de 16 bits e filtro de croma.
- **Desempenho:** a conversao de pixels roda em varias threads (metade dos
  nucleos, ate 8), o pool de surfaces cresce conforme a GPU precisa e a thread
  de saida nao ocupa mais um nucleo inteiro esperando o encoder.
- Bitrate maximo: 400 Mbps.

Se o driver nao aceitar alguma ferramenta (pre-analise, B-frames, QVBR), o
plugin tenta de novo com menos ferramentas e registra no log do Resolve o que
usou. A exportacao nao falha por isso.

### Configuracao sugerida

| Uso | Codec | Controle de taxa | Ajuste |
| --- | --- | --- | --- |
| Arquivo final 1080p | AV1 10-bit ou H.265 10-bit | Quality VBR | qualidade 18 a 22, maximo 40 Mbps |
| Arquivo final 4K | AV1 10-bit ou H.265 10-bit | Quality VBR | qualidade 18 a 22, maximo 100 Mbps |
| Upload com bitrate fixo | qualquer | High Quality VBR | bitrate alvo do site |
| Compatibilidade maxima | H.264 8-bit | Quality VBR | qualidade 18 a 20, B-frames 2 |

Em placas RDNA 3, AV1 e H.265 ficam perto do NVENC nos bitrates de exportacao.
O H.264 da AMD continua mais fraco que o da Nvidia, entao prefira AV1 ou H.265
quando o destino aceitar.

## Licenca

O codigo original de SrDeTs usa uma licenca permissiva baseada na MIT, com
excecoes para componentes de terceiros. Consulte [LICENSE](LICENSE) e
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

Os headers AMD AMF usados na compilacao preservam seus avisos MIT e sao obtidos
do sistema. Arquivos originados ou derivados do SDK da Blackmagic Design
continuam sujeitos aos termos aplicaveis desse SDK. O projeto nao incorpora nem
usa codigo GPL do FFmpeg.

## Requisitos

- Linux x86-64
- DaVinci Resolve Studio
- GPU AMD com suporte de hardware ao codec selecionado
- driver AMD/Mesa funcional
- runtime AMD AMF fornecendo `libamfrt64.so.1` (so para exportar; nao e
  necessario para compilar)
- pacote de desenvolvimento `amf-headers`
- CMake 3.20 ou mais recente
- compilador com C++20

No Arch Linux, CachyOS e derivados, instale o runtime AMF pelo AUR:

```bash
sudo pacman -S amf-headers
yay -S amf-amdgpu-pro
sudo ldconfig
```

O pacote `amf-headers` e necessario para compilar o plugin. O pacote
`amf-amdgpu-pro` fornece o runtime necessario para carregar e usar o plugin no
Resolve. Um nao substitui o outro.

Confirme que o runtime esta visivel:

```bash
ldconfig -p | grep libamfrt64.so.1
```

Resultado esperado inclui um caminho como:

```text
libamfrt64.so.1 => /usr/lib/libamfrt64.so.1
```

## Compilacao

```bash
cmake -S . -B build
cmake --build build -j"$(nproc)"
ctest --test-dir build --output-on-failure
```

Artefato principal:

```text
build/amf_encoder_plugin.dvcp
```

O build tambem gera a estrutura:

```text
build/amf_encoder_plugin.dvcp.bundle/Contents/Linux-x86-64/amf_encoder_plugin.dvcp
```

## Instalacao

Crie o bundle e instale o binario:

```bash
sudo install -d /opt/resolve/IOPlugins/amf_encoder_plugin.dvcp.bundle/Contents/Linux-x86-64
sudo install -m 755 build/amf_encoder_plugin.dvcp \
  /opt/resolve/IOPlugins/amf_encoder_plugin.dvcp.bundle/Contents/Linux-x86-64/amf_encoder_plugin.dvcp
```

### Remocao

```bash
sudo rm -rf /opt/resolve/IOPlugins/amf_encoder_plugin.dvcp.bundle
```

## Comportamento no Linux

O plugin define `DISABLE_LSFG=1` antes de inicializar AMF. Isso evita que a
camada LSFG interna do runtime interfira na criacao do contexto Vulkan.

O aviso abaixo vem do Mesa e nao indica falha de encode:

```text
radv: RADV_PERFTEST=video_decode is deprecated
```

### Encoder nao aparece

1. Confirme o caminho e permissao do `.dvcp`.
2. Confirme `libamfrt64.so.1` com `ldconfig -p | grep libamfrt64`.
3. Reinicie completamente o Resolve.
4. Verifique `~/.local/share/DaVinciResolve/logs/ResolveDebug.txt` por falha de carregamento do plugin.

### Exportacao falha ao abrir o encoder

Procure linhas `AMF encoder:` em `ResolveDebug.txt`. Elas mostram qual
configuracao foi aceita ou qual propriedade o driver recusou.

## Limitacoes

- Nao existe fallback por CPU.
- HEVC/H.265 aparece com os containers MP4 e MOV.
- HEVC/H.265 em MKV nao esta disponivel.
- H.264 10-bit nao esta disponivel.
- Suporte real a HEVC, AV1 e P010 depende do hardware e runtime AMD.
- B-frames so existem no H.264 nas placas atuais.
- O plugin codifica video; ele nao controla bugs de audio ou do muxer do
  Resolve.

## Apoie o projeto

O desenvolvimento pode ser apoiado pelo [Ko-fi do SrDeTs](https://ko-fi.com/srdets).

As doacoes sao inteiramente voluntarias. Elas nao representam uma compra e nao
concedem licenca adicional, garantia, suporte, prioridade no desenvolvimento ou
acesso exclusivo a funcionalidades. O uso e a disponibilidade do projeto nao
dependem de uma doacao.
