# Licenciamento Faaze — MIXAURA AT 2001

## Arquitetura

O plugin usa a API oficial de **signed leases** da Faaze, indicada para plugins
JUCE que precisam validar licenças offline:

- Store slug: `jonatan-saldanha-de-lacerda-cardoso`
- License Code do produto: `mixauraat`
- Base URL: `https://faaze.com/l/jonatan-saldanha-de-lacerda-cardoso`
- Endpoints: `POST /v1/activate`, `/v1/refresh` e `/v1/deactivate`
- Respostas de ativação/renovação: lease `zl1.<payload>.<assinatura>` verificada
  com Ed25519 e com a chave pública do produto compilada no plugin.

Esta integração de leases não usa App Key nem chave administrativa. A chave
privada de assinatura permanece nas configurações da Faaze; nunca a copie para
o repositório, para o plugin ou para o workflow. A API App Key é a alternativa
online da Faaze e não é usada neste produto.

## Ativação para compradores

1. Abra o MIXAURA AT 2001 e insira a chave individual recebida após a compra.
2. O plugin envia a chave, o License Code e um identificador deste computador
   por HTTPS para a Faaze, fora da thread de áudio.
3. O plugin só libera o processamento depois de validar a assinatura Ed25519,
   o produto, o dispositivo e as datas da lease.
4. No Windows, a lease e a chave são armazenadas cifradas pelo DPAPI do usuário.
5. A lease é renovada quando atinge 7 dias. Uma lease assinada válida pode
   autorizar o plugin offline até sua expiração, no máximo 30 dias após a emissão.

Não é necessário informar e-mail, criar senha compartilhada ou inserir uma
senha mestra. Cada comprador usa sua própria chave de licença.

Para liberar o computador, clique com o botão direito no indicador de status
do plugin, escolha **Desativar licença neste computador** e confirme. A
desativação usa `POST /v1/deactivate`; a disponibilidade de uma nova ativação
depende do limite definido para a licença.

## Administração do proprietário

- Administre produto, vendas, limite de ativações, reembolsos e revogações no
  painel Faaze da conta proprietária.
- Configure o produto com License Code `mixauraat` e mantenha a chave privada de
  assinatura somente na Faaze.
- A chave pública, o License Code e o slug da loja são configuração pública do
  cliente. Uma revogação no painel é aplicada à próxima renovação; um computador
  mantido offline continua sujeito à validade da lease já assinada.
- O workflow Windows não precisa de credencial de administração nem de App Key.
  Não cadastre uma Secret Key `fz_sk_...` no GitHub Actions.

## Falhas e áudio

- Licença inválida, revogada, para outro produto/dispositivo ou expirada é
  recusada; o plugin apresenta mensagem e mantém o caminho seco com a latência
  existente.
- Se a internet falhar e houver uma lease válida em cache, o plugin continua
  autorizado até a expiração assinada e tenta renovar depois. Sem lease válida,
  a ativação aguarda conexão.
- Tempo limite de rede: 12 segundos, executados apenas na thread de licença.
- `processBlock()` consulta apenas o snapshot `std::atomic<bool>` de autorização;
  não executa rede, disco, DPAPI, JSON ou criptografia.

## Referência oficial

- [Validação de licenças Faaze](https://faaze.com/docs/licensing)
- [Guia Faaze para chaves e leases em plugins JUCE](https://faaze.com/guides/juce-license-keys.md)
