# MIXAURA AT 2001 — validação do projeto

## Ambiente auditado

- Repositório: `pflestudio-spec/MIXAURA_AT-03-007`
- Framework: C++17, JUCE 8.0.4 e CMake 3.22+.
- Ambiente local: Linux x86_64, CMake 3.28.3, GCC 13.3.0, OpenSSL 3.0.13.
- O código da aplicação foi recuperado do ZIP fornecido; o checkout original
  continha somente `README.md`.

## Licenciamento

O cliente usa as rotas documentadas de lease Faaze (`/v1/activate`,
`/v1/refresh` e `/v1/deactivate`) no slug e License Code definidos para o
produto. Ele valida a assinatura Ed25519, o vínculo de produto/dispositivo e a
validade antes de ativar o processamento. Lease e chave do comprador são
persistidas com DPAPI no Windows. HTTP, criptografia e disco ficam fora de
`processBlock()`, que consulta somente o snapshot atômico de autorização.

O SDK JUCE referenciado no guia da Faaze não estava disponível no repositório
GitHub indicado quando a auditoria foi feita; foi usada a API pública
documentada e OpenSSL 3 para verificar Ed25519. O fluxo exige conexão para
ativação/renovação; uma lease assinada válida permite uso offline até expirar.

## Testes locais

| Validação | Resultado |
|---|---|
| CMake configure e build Release Linux (VST3, Standalone e testes) | Aprovado |
| DSP/offline | Aprovado |
| Qualidade de áudio | Aprovado |
| Segurança realtime | Aprovado |
| Presets | Aprovado |
| Vetores criptográficos Ed25519 RFC 8032 e rejeição de assinatura alterada/truncada | Aprovado |
| Guardrails estáticos de licenciamento | Aprovado |
| Windows x64 / MSVC 2022 Release (VST3 e Standalone) | Aprovado no [GitHub Actions run 48250237229](https://github.com/pflestudio-spec/MIXAURA_AT-03-007/actions/runs/48250237229) |
| CTest no Windows | 6/6 aprovados |
| pluginval Windows, strictness 5 | Aprovado |
| ZIP Windows x64 e verificação SHA-256 | Aprovados; artefato `mixaura-at-2001-win64-ci-1` no run |
| Ativações e revogações reais de compradores | Não executadas |
| FL Studio em Windows | Não executado neste ambiente |

Testes reais de licença exigem chaves individuais e alterações de estado na
loja Faaze do proprietário. Não foram enviadas chaves fictícias nem alterado
qualquer registro da loja. pluginval verificou o plugin VST3, mas não substitui
um teste de instalação e uso dentro do FL Studio.
