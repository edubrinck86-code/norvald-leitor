# Leitor (Norvald OS)

Leitor de documentos feito a partir da janela do Evince 48.1, ligado nas bibliotecas `libevview3` e
`libevdocument3` do Debian 13. Licença GPL-2.0-or-later (ver `COPYING` e `AUTHORS`); os arquivos herdados que foram
alterados dizem isso no cabeçalho.

    norvald-leitor arquivo.pdf
    norvald-leitor -i 12 -l "trecho" arquivo.pdf     # página física 12, trecho destacado
    norvald-leitor 'norvald://<trabalho>/<caminho>#<página>:<ordem>?v=<versão>&t=<trecho>'

Os links `norvald://` seguem o contrato v1 do motor; a pasta do trabalho vem do motor local (127.0.0.1:8794). Abrir um
arquivo pelo caminho não precisa do motor. Página e zoom ficam em `~/.local/state/norvald-leitor/`.

A compilação é feita no GitHub Actions (`.github/workflows/leitor.yml`). Pastas: `shell/`, `libmisc/`, `properties/`
e `cut-n-paste/` vêm do Evince; `norvald/` é o que é nosso.
