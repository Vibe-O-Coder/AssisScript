# Confirmação IME em formulários HTDL

O shell chama `pagepresent::text_events` e, depois, `pageime::events`
na janela com um Frame de edição publicado. A composição e a lista de
candidatos usam a interface do Windows. O provider posiciona a
composição no campo foco da projeção. Quando recebe o resultado
completo, converte o UTF-16 do Windows para até 1.024 bytes UTF-8.

A janela entrega o evento 15 com tamanho e instância do documento.
`Session.dispatch` vincula a ação ao campo em foco. O shell deve
construir `pageime::Result(window,event)` antes da próxima chamada de
`poll`, conferir o status positivo e usar `Session.paste_field`.
A publicação usa `Session.publish_reflow` para aplicar de uma vez
texto, seleção, raster e valor MSAA. Um resultado fora da linha
única ou da capacidade do campo é recusado antes da publicação.

Copiar o resultado consome o pedido. A janela guarda até oito
resultados pendentes. Mudança de projeção, perda de foco, desativação
de entrada e fechamento invalidam o estado. O perfil aceita confirmações
que chegam em `WM_IME_COMPOSITION` após o início da composição.
São necessários o provider Windows x64 e os símbolos da extensão IME.
O [exemplo 74](../exemplos/74_editable_forms_window.assis) contém o
fluxo de eventos e a transação.

Os testes exercitam UTF-16 inteiro e malformado, limites, consumo
único, rejeição após mudança de documento, rollback e comparação de
rasters. IMEs independentes fornecem a composição do usuário. O
perfil conserva o desenho do texto confirmado pelo Frame.
[Mensagens Win32](https://learn.microsoft.com/en-us/windows/win32/intl/wm-ime-composition) ·
[Leitura do resultado](https://learn.microsoft.com/en-us/windows/win32/api/immdev/nf-immdev-immgetcompositionstringw)
