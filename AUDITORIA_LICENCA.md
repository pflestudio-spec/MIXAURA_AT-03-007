# Auditoria de licenciamento — MIXAURA AT 2001

## Resultado técnico

- Cliente implementado para a signed-lease API documentada da Faaze.
- Store slug e License Code definidos a partir dos dados fornecidos pelo
  proprietário; a chave pública Ed25519 é usada apenas para verificação.
- Ativação, renovação após 7 dias e desativação usam os endpoints e envelopes
  descritos pela documentação oficial.
- O token só libera o produto após verificar a assinatura, `product`, `device`,
  `tier`, `iat`, `exp` e, para trial, `trial_end`.
- Cache da lease e chave individual cifrados com DPAPI no perfil do Windows.
- O dispositivo é representado por 32 dígitos hexadecimais derivados de SHA-256;
  o identificador bruto não é enviado.
- HTTP com timeout de 12 segundos, resposta explícita para falhas e redirects
  desativados. Rede, parsing, criptografia e DPAPI não são chamados pelo
  callback de áudio.
- Sem lease utilizável, o DSP mantém o bypass seco alinhado à latência reportada.
- O SDK JUCE ligado no guia oficial não estava acessível no repositório indicado;
  por isso o cliente usa as rotas públicas documentadas e OpenSSL 3 para
  verificação Ed25519.

## Evidência e limites

- Teste criptográfico local: vetor Ed25519 RFC 8032 aprovado; mensagens alteradas
  e assinatura truncada recusadas.
- Guardrails estáticos de endpoints, bindings, verificação criptográfica,
  persistência DPAPI e separação da thread de áudio aprovados.
- CMake/Release Linux VST3 e Standalone construídos; seis testes CTest passaram.
- A ativação, revogação, expiração e limite de dispositivos de compradores reais
  não foram executados: exigem chaves individuais e estado de produção da loja.
  Nenhuma chave de teste foi inventada nem enviada à Faaze.
- O binário Linux não é um build Windows; Windows/MSVC, pluginval Windows e
  FL Studio dependem do workflow/ambiente Windows e ainda precisam de evidência
  de execução correspondente.

## Documentação oficial consultada

- https://faaze.com/docs/licensing
- https://faaze.com/guides/juce-license-keys.md
