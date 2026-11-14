# robots

`robots::allowed(body, agent, target)` avalia o corpo de um `robots.txt`
obtido com sucesso para a origem do alvo. Passe o identificador de produto
do crawler e o caminho absoluto com query opcional, sem fragmento. O
resultado é 1 para permitir, 0 para recusar, -1 para entrada inválida e
-4 para quota ou falha de alocação. O consumidor deve suspender o acesso
se receber um resultado negativo.

O perfil reúne grupos com o mesmo identificador de produto ignorando caixa,
com fallback para `*`. A regra mais específica vence. Empates favorecem
`Allow`. O parser aceita comentários, BOM UTF-8, CRLF, regras com `*` e
`$`. A comparação distingue maiúsculas de minúsculas no alvo e conserva a
distinção entre delimitadores literais e seus equivalentes percent-encoded.
Linhas inválidas são ignoradas. [RFC 9309](https://www.rfc-editor.org/rfc/rfc9309.html).

O módulo admite corpo de até 512 KiB, alvo de até 8.191 bytes, 1.024
comparações de regras e oito milhões de passos de expansão. O host ainda
deve tratar obtenção, status HTTP, cache, redirects e isolamento de rede.
