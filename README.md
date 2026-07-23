# Kalman Fractal D7

Porte C++/MQL5 de um indicador de suavizacao adaptativa (filtro de Kalman aplicado sobre EMA fracionaria) para uso como Custom Indicator no MetaTrader 5.

**🇧🇷 Português** · [🇺🇸 English](#english)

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

---

## English

C++/MQL5 port of an adaptive smoothing indicator (a Kalman filter applied over a fractional EMA) for use as a Custom Indicator in MetaTrader 5.

![Kalman Fractal D7](screenshot.png)

### What it is

This indicator implements a single-state Kalman filter (state, covariance P, gain K) whose input measurement is not the raw price but a fractional EMA — an exponential moving average computed with a sub-integer period (e.g. 0.5). This pre-conditioning makes the input oscillate around price in a controlled way, amplifying the innovation (the residual between the measurement and the estimated state) exactly at the market's structural turning points, instead of weighting every bar equally.

The Kalman gain is recomputed every bar as K = P / (P + R). The two parameters that drive this gain are not fixed:

- Process variance (Q) and measurement-noise variance (R) are derived from the ATR-normalized residual variance, observed over short and long windows — the filter uses its own tracking error as a calibration input instead of relying only on an external volatility proxy.
- A minimum floor on R (R Gate) prevents the filter from becoming overconfident during low-volatility periods, where residual variance tends to collapse.

The result is two Kalman filters plotted simultaneously — a "base" and a "fast" one, each with its own Q/R pair — that flatten out in ranging markets (as residual variance drops, Q falls relative to R, the gain decreases, and the filter trusts the previous state more than the new measurement) and react faster during directional breakouts. Comparing the two filters visually is a way to gauge responsiveness under different Q/R calibrations.

This is a port of an indicator originally published in Pine Script on TradingView, authored by **et20tradeview**, reimplemented from scratch in C++ (calculation engine, compiled as a DLL) and MQL5 (indicator wrapper for MetaTrader 5).

### Installation — precompiled version

1. Copy `kalman_d7.dll` into your MetaTrader 5 terminal's `MQL5/Libraries` folder.
2. Copy `TV_01_KalmanD7.ex5` into the same terminal's `MQL5/Indicators` folder.
3. Restart MetaTrader 5 (or right-click "Indicators" in the Navigator and refresh the list).
4. Drag the `TV_01_KalmanD7` indicator from the Navigator onto the chart.

### Build from source

1. Compile the C++ engine (`kalman_d7`) with g++/MinGW-w64 using the `build.sh` script included in `src/cpp/` — it produces `kalman_d7.dll`.
2. Open `src/mql5/TV_01_KalmanD7.mq5` in MetaEditor and compile with F7 to produce `TV_01_KalmanD7.ex5`.

### License

This repository is licensed under MPL-2.0. The original indicator logic in Pine Script was authored by et20tradeview, independently reimplemented here in C++ and MQL5.

### Disclaimer

Educational and technical-analysis use only. This material does not constitute investment advice.
