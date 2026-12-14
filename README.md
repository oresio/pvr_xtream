# Xtream Codes PVR Client for Kodi

Cliente PVR nativo para Kodi, baseado na arquitetura do IPTV Simple Client (branch Omega com o suporte Xtream portado), com autenticação Xtream Codes integrada.

## Âmbito

- Autenticação por URL do servidor, utilizador e palavra-passe.
- Importação de canais de TV e categorias através da API Xtream Codes.
- Logos e identificadores EPG dos canais.
- EPG XMLTV obtido a partir do endpoint `xmltv.php` do mesmo servidor.
- Reprodução entregue ao leitor nativo do Kodi.
- Suporte ao formato de stream TS ou HLS.
- Suporte a servidores de reserva.
- Gestão PVR, cache, grupos, atualização e ciclo de ligação herdados da arquitetura IPTV Simple.

Não inclui catálogo VOD de filmes ou séries.

## Configuração

No Kodi:

1. Abrir **Definições → Add-ons → Os meus add-ons → Clientes PVR**.
2. Selecionar **Xtream Codes PVR Client → Configurar**.
3. Introduzir o URL base do servidor, username e password.
4. Definir servidores de reserva, se existirem.
5. Escolher TS ou HLS conforme o fornecedor.
6. Ativar o cliente em **Definições → PVR e TV em direto**.

Não é necessário criar, descarregar ou indicar uma lista M3U ou um ficheiro XMLTV. O cliente consulta a API Xtream Codes e usa internamente o parser de canais já existente na arquitetura IPTV Simple. A representação M3U é gerada em memória; não é um ficheiro externo nem uma configuração pedida ao utilizador.

## Compilação

O workflow GitHub Actions prepara o código upstream fixado no branch `Omega` e porta o suporte Xtream do commit `8d34d40c7cf5a01b7ee88df01c3bb6ac2c0ec0c7`, aplica a identidade `pvr.xtreamcodes` e constrói o addon contra a API PVR do Kodi 21 Omega.

A compilação Linux x86_64 é apenas para Kodi Linux x86_64. Não instalar esse pacote em Android/Fire TV. Builds Android ARM/ARM64 e outras plataformas exigem toolchains e pacotes próprios.

## Licença e origem

O código base mantém os avisos de copyright e a licença GPL-2.0-or-later do projeto IPTV Simple Client. A implementação Xtream Codes é derivada da branch Omega do repositório oficial, com a implementação Xtream portada:

https://github.com/kodi-pvr/pvr.iptvsimple/tree/Q
