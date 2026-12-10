# MIXAURA AT 03 — auditoria técnica e de entrega

## Escopo

- Repositório exclusivo: `pflestudio-spec/MIXAURA_AT-03-007`
- Branch de entrega: `feat/mixaura-at-2001-faaze`
- Produto: MIXAURA AT 2001 — Auto-Tune monofônico VST3 para Windows x64.
- Build: Windows Server 2022, MSVC 2022, JUCE 8.0.4, C++17, Release.
- DSP: detector YIN, quantização por escala, correção de trajetória e deslocamento TD-PSOLA.

## Correções desta continuação

- YIN/F0: acrescentada uma proteção contra erro de oitava quando o segundo, terceiro ou quarto harmônico domina o fundamental. Se o primeiro dip CMNDF for relativamente fraco, o detector verifica períodos múltiplos e só troca para o período mais longo quando encontra uma evidência significativamente melhor. Foi adicionada uma regressão com fundamental em 110, 150, 220 e 350 Hz, harmônico 2 mais forte, em 44,1/48/96 kHz.
- Correção de notas: mantém confiança mínima por frame, mediana temporal, histerese e confirmação de mudança de nota; o deslocamento da correção é suavizado por Speed e Note Transition.
- PSOLA: mantém período válido durante falhas breves do detector, usa caminho seco com a mesma latência para respiração/consoantes e faz crossfade de entrada/saída da ressíntese.
- Vibrato: centro da nota é acompanhado separadamente da modulação; o controle permite desligar, preservar ou aumentar a profundidade.
- Auto Key: durante a escuta o wet é desativado enquanto o detector continua analisando o sinal original; o botão de aplicar só habilita após pelo menos 3 s de evidência, confiabilidade interna e confiança de pelo menos 50%.
- Interface: mantidos controles de escala/ROOT, notas manuais, MIDI NOTES, presets, ganhos, medidores, bypass, monitor e parâmetros de correção.

## Evidência de validação automatizada

A execução CI usada como base de entrega deve ser consultada pelo SHA/execução mais recente da branch no GitHub. O workflow compila o plugin e executa:

- CTest: DSP, áudio/continuidade, segurança realtime e presets.
- Render de voz humana licenciada (Vocadito, CC BY 4.0), em configurações Natural e Aggressive e nos presets de fábrica.
- pytest de integridade de formato/duração, ausência de clipping/silêncio, mudança real do áudio e quedas sustentadas de nível.
- pluginval com strictness 5, incluindo abertura do plugin/editor, processamento, estado, automação, parâmetros e barramentos.
- Build do bundle VST3 e Standalone Windows x64, seguido de criação do ZIP de instalação.

### Render de voz humana observado na execução CI anterior

Fixture: `vocadito_37.wav`, 38,736 s, mono, 44,1 kHz.

| Métrica | Original | Natural | Aggressive |
|---|---:|---:|---:|
| RMS | 0,0815823 | 0,0813335 | 0,0811354 |
| Pico | 0,361725 | 0,361247 | 0,360607 |
| Maior salto entre amostras | 0,0637512 | 0,0617371 | 0,0617371 |
| Amostras clipadas | 0 | 0 | 0 |
| Frames F0 com voz | 6015 | 5947 | 5932 |
| Mediana F0 | 288,028 Hz | 289,829 Hz | 293,209 Hz |

As verificações automáticas dessa fixture passaram, inclusive a checagem de quedas sustentadas severas. Os 18 presets também produziram áudio diferente da entrada e sem amostras clipadas.

**Interpretação correta:** esse teste comprova renderização de uma gravação vocal real e integridade objetiva básica. Não prova erro de afinação em cents contra uma partitura/ground truth, nem substitui escuta humana.

## Compatibilidade e latência

- O pacote inclui VST3 Windows x64 e aplicação Standalone.
- pluginval strictness 5 é a validação automatizada principal. O subteste opcional externo chamado `VST3 validator` pode ser ignorado quando o executável dedicado não está configurado; isso deve permanecer registrado como limitação.
- A latência calculada pelo lookahead e pelos grãos PSOLA é aproximadamente 41 ms e é informada ao host por `setLatencySamples`; a DAW pode compensá-la na reprodução. Pode ser perceptível ao monitorar a voz ao vivo.

## Limitações que permanecem

- O arquivo pessoal `AUDIO AUTO TUNE MIXAURA TESTE.WAV` não estava entre os anexos disponíveis nesta execução. Nenhum outro arquivo foi tratado como se fosse esse WAV.
- Não foi feita escuta humana A/B, comparação cega com Waves Tune ou sessão manual dentro do FL Studio neste ambiente.
- O detector é monofônico. Voz isolada/melodia é o caso adequado; acordes, backing vocals simultâneos e instrumentos sobrepostos podem reduzir a precisão.
- Testes automatizados não garantem ausência universal de artefatos em todos os microfones, drivers, computadores, buffers e performances.
- A prontidão comercial do licenciamento ainda requer testes ponta a ponta de ativação, revogação, troca de dispositivo, envio de e-mail, concorrência de códigos e configuração dos segredos de produção.

## Conclusão

O projeto contém uma implementação própria de Auto-Tune, não o projeto Pitch Corrector. A entrega só deve ser marcada como aprovada quando a execução CI do commit final desta branch concluir com sucesso e o artefato correspondente for baixado e inspecionado. A validação sonora final com o WAV pessoal e dentro do FL Studio continua pendente até esses materiais/testes estarem disponíveis.
