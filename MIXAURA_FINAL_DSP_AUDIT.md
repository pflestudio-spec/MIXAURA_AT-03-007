# MIXAURA AT 2001 — auditoria técnica

## Escopo e versão

- Repositório: `pflestudio-spec/MIXAURA_AT-03-007`
- Branch: `feat/mixaura-at-2001-faaze`
- Commit da compilação examinada: `95cfe4414404dd881f05019011d55e03350fbcae`
- Plataforma de build: Windows Server 2022, x64, MSVC 2022, Release
- Framework: JUCE 8.0.4; C++17; CMake
- Processamento: detector YIN monofônico, quantização por escala e deslocamento TD-PSOLA.

## Resultados confirmados na CI

| Verificação | Resultado |
|---|---|
| Configuração CMake e compilação VST3/Standalone Windows x64 | Aprovado |
| Testes automatizados CTest | 4/4 aprovados |
| Testes de DSP e afinação sintética | Aprovados |
| Testes de continuidade/qualidade com sinais sintéticos | Aprovados |
| Segurança realtime do TuneEngine: alocação dinâmica após prepareToPlay | 0 alocações detectadas |
| Blocos variáveis e alinhamento de latência | Aprovados |
| Presets | Aprovados |
| pluginval, strictness 5 | SUCCESS |
| Pacote ZIP Windows x64 | Gerado |

O pluginval reportou sucesso. O subteste separado chamado "VST3 validator" foi ignorado porque o executável externo do validador não foi configurado; isso não invalida o resultado geral do pluginval, mas deve ser registrado.

## Revisão do processamento de áudio

- O áudio é processado por um detector YIN, corretor de nota/escala e motor TD-PSOLA.
- O motor mantém caminho seco com latência fixa, suaviza ganho e mistura, e evita redimensionamento de buffers no caminho DSP depois da preparação.
- Os testes sintéticos cobrem 44,1 kHz, 48 kHz e 96 kHz, várias notas, escalas, velocidades de correção, vibrato, formante, ganho, bypass e continuidade após pequenos intervalos.
- O teste realtime exercita blocos de tamanhos diferentes, mede latência por impulso e monitora alocações no TuneEngine.

## Limites que não podem ser declarados como aprovados

- Não foi feito teste auditivo humano com gravações reais de vozes nem comparação cega com Waves Tune.
- Não foi executado teste manual dentro do FL Studio nesta execução.
- O detector é monofônico: vocais isolados são o caso de uso adequado; acordes, backing vocals simultâneos e instrumentos sobrepostos podem confundir a detecção.
- Testes com tons sintéticos não garantem ausência absoluta de estalos, artefatos ou travamentos em todos os computadores, drivers, buffers e gravações.
- pluginval não substitui teste prolongado no host real.

## Licenciamento — pendências para venda

O código atual aponta para a API Zite própria, com ativação de comprador, validação de token/dispositivo e acesso do proprietário. A ativação local no Windows usa DPAPI; a rede e a persistência são executadas fora do callback de áudio.

Ainda não há evidência de teste ponta a ponta de envio real de e-mail, ativação de comprador, revogação, transferência de dispositivo ou estoque de 2.000 códigos. A configuração do segredo `ZITE_OWNER_MASTER_PASSWORD` no workspace também não foi confirmada nesta auditoria. Portanto, não declarar o licenciamento pronto para clientes até executar esses testes.

A revisão estática identificou pontos a reforçar antes de uma operação comercial: adicionar limitação de tentativas ao endpoint público de acesso do proprietário; tornar a reserva de códigos concorrente/atômica; e tratar falhas ao salvar a ativação local sem marcar a licença como ativada. A rotação do segredo mestre também exige cuidado, pois ele participa da derivação da chave que protege o estoque já gerado.

## Conclusão

A versão examinada **compila e passa pelos testes automatizados de DSP, realtime, presets e pluginval**. Isso confirma uma base técnica promissora para correção vocal monofônica. Não comprova paridade sonora com Waves Tune, ausência universal de artefatos, validação manual no FL Studio nem prontidão comercial do licenciamento. Esses itens exigem os testes reais listados acima.
