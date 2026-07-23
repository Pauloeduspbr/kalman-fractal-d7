# Kalman Fractal D7

Porte C++/MQL5 de um indicador de suavizacao adaptativa (filtro de Kalman aplicado sobre EMA fracionaria) para uso como Custom Indicator no MetaTrader 5.

![Kalman Fractal D7](screenshot.png)

## O que e

Este indicador implementa um filtro de Kalman de estado unico (state, covariancia P, ganho K) cuja medicao de entrada nao e o preco bruto, mas uma EMA fracionaria — ou seja, uma media exponencial calculada com periodo sub-inteiro (por exemplo 0.5). Esse pre-condicionamento faz a entrada oscilar em torno do preco de forma controlada, amplificando a inovacao (residuo entre medicao e estado estimado) exatamente nos momentos de transicao estrutural do mercado, em vez de tratar cada barra com o mesmo peso.

O ganho de Kalman e recalculado a cada barra como K = P / (P + R). Os dois parametros que governam esse ganho nao sao fixos:

- A variancia de processo (Q) e a variancia de ruido de medicao (R) sao derivadas da variancia do residuo normalizada por ATR, observada em janelas curtas e longas — o filtro usa seu proprio erro de rastreamento como insumo de calibracao, em vez de depender so de um proxy externo de volatilidade.
- Um piso minimo de R (R Gate) evita que o filtro fique excessivamente confiante em periodos de baixa volatilidade, onde a variancia residual tende a colapsar.

O resultado sao dois filtros de Kalman plotados simultaneamente — um "base" e um "fast", cada um com seu proprio par Q/R — que se achatam em mercados laterais (quando a variancia residual cai, Q cai em relacao a R, o ganho diminui e o filtro passa a confiar mais no estado anterior do que na nova medicao) e reagem mais rapido em rompimentos direcionais. A comparacao visual entre os dois filtros serve para avaliar responsividade sob diferentes calibracoes de Q/R.

Este e um porte de um indicador originalmente publicado em Pine Script na TradingView, de autoria de **et20tradeview**, reimplementado do zero em C++ (motor de calculo, compilado como DLL) e MQL5 (wrapper de indicador para o MetaTrader 5).

## Instalacao — versao pre-compilada

1. Copie `kalman_d7.dll` para a pasta `MQL5/Libraries` do seu terminal MetaTrader 5.
2. Copie `TV_01_KalmanD7.ex5` para a pasta `MQL5/Indicators` do mesmo terminal.
3. Reinicie o MetaTrader 5 (ou clique com o botao direito em "Indicadores" no Navegador e atualize a lista).
4. Arraste o indicador `TV_01_KalmanD7` do Navegador para o grafico desejado.

## Build a partir do codigo-fonte

1. Compile o motor em C++ (`kalman_d7`) com g++/MinGW-w64 usando o `build.sh` incluso em `src/cpp/` — o script gera `kalman_d7.dll`.
2. Abra `src/mql5/TV_01_KalmanD7.mq5` no MetaEditor do MetaTrader e compile com F7 para gerar `TV_01_KalmanD7.ex5`.

## Licenca

Este repositorio e licenciado sob MPL-2.0. A logica original do indicador em Pine Script e de autoria de et20tradeview, aqui reimplementada de forma independente em C++ e MQL5.

## Aviso

Uso educacional e de analise tecnica. Este material nao constitui recomendacao de investimento.
