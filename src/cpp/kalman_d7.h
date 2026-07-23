//+------------------------------------------------------------------+
//| kalman_d7.h                                                      |
//| Engine C++ do indicador "Kalman D7"                              |
//| (Fractional EMA Kalman Filter [D7], (c) et20tradeview, MPL-2.0)  |
//|                                                                  |
//| Porte de:                                                        |
//|   indicadores_tradingview/01_Fractional_EMA_Kalman_Filter_D7_.../ |
//|   source.pine  (Pine v6)                                         |
//|                                                                  |
//| CONTRATO DLL <-> MQL5 (x64) — mesmo padrao do laguerre_rsi:       |
//| - extern "C" + __stdcall; so int/double/double* na fronteira.     |
//| - SEM estado global: todo estado recorrente vive nos buffers      |
//|   INDICATOR_CALCULATIONS do MQL5, preservados entre ticks.        |
//|   Logo, sem mutex e com recalculo incremental == completo.        |
//| - Sem excecoes, sem alocacao, sem I/O.                            |
//|                                                                  |
//| SEMANTICA DO PINE REPLICADA (o ponto delicado deste indicador):   |
//| - `na` do Pine = NaN IEEE aqui. nz(x,d) e math.max propagam na    |
//|   exatamente como no Pine.                                        |
//| - ta.rma(src,len): alpha=1/len, semente = ta.sma(src,len); antes  |
//|   de haver `len` valores nao-na o resultado e `na`.               |
//| - ta.atr(len) = ta.rma(ta.tr(true), len); ta.tr(true) na primeira |
//|   barra = high-low.                                              |
//| - Durante o warmup do ATR, residual_variance e `na`, portanto     |
//|   r_adaptive e k_gain sao `na` e o `if not na(k_gain)` do Pine    |
//|   NAO atualiza o estado: kf_state segue nz(p_state, src) e a      |
//|   covariancia so acumula q_process. Isso e comportamento do       |
//|   original, nao um bug do porte.                                  |
//+------------------------------------------------------------------+
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

#define KALMAN_D7_ABI_VERSION 1

__declspec(dllexport) int __stdcall KalmanD7Version(void);

//+------------------------------------------------------------------+
//| KalmanD7Calculate                                                 |
//|                                                                   |
//| Calcula o intervalo [start, rates_total-1]. Indice 0 = barra mais |
//| antiga (mesma orientacao dos arrays de OnCalculate).              |
//|                                                                   |
//| ENTRADA                                                           |
//|   src            preco aplicado (o input "Source" do Pine)        |
//|   high, low, cls OHLC necessarios ao True Range                   |
//|                                                                   |
//| ESTADO/SAIDA (buffers do indicador, devem persistir entre ticks)  |
//|   ema1, ema2     EMAs fracionarios encadeados                     |
//|   atr            ta.atr(14) — NaN durante o warmup                |
//|   kf_b, pcov_b   estado e covariancia do filtro base              |
//|   rvar_b         residual_variance base (NaN no warmup)           |
//|   rmaR_b, rmaQ_b RMAs longa/curta da residual_variance base       |
//|   smooth_b       SAIDA base = pine_ema(kf_b, 3)                   |
//|   ..._s          idem para o filtro rapido (smooth_s usa ema 5)   |
//|                                                                   |
//| PARAMETROS (espelham os input() do Pine)                          |
//|   factor1, factor2   comprimentos FRACIONARIOS dos EMAs (0.5)     |
//|                      alpha=2/(len+1) pode passar de 1 — e         |
//|                      intencional no original (EMA oscilatorio)    |
//|   r_ratio_*         lookback da RMA longa (R)                     |
//|   q_ratio_*         multiplicador do ruido de processo (Q)        |
//|   r_gate_*          multiplicador do piso de R                    |
//|                                                                   |
//| Retorno: rates_total em sucesso; -1 em argumento invalido.        |
//+------------------------------------------------------------------+
__declspec(dllexport) int __stdcall KalmanD7Calculate(
   const double *src,
   const double *high,
   const double *low,
   const double *cls,
   double       *ema1,
   double       *ema2,
   double       *atr,
   double       *kf_b,
   double       *pcov_b,
   double       *rvar_b,
   double       *rmaR_b,
   double       *rmaQ_b,
   double       *smooth_b,
   double       *kf_s,
   double       *pcov_s,
   double       *rvar_s,
   double       *rmaR_s,
   double       *rmaQ_s,
   double       *smooth_s,
   int           rates_total,
   int           start,
   double        factor1,
   double        factor2,
   int           r_ratio_b,
   double        q_ratio_b,
   double        r_gate_b,
   int           r_ratio_s,
   double        q_ratio_s,
   double        r_gate_s);

#ifdef __cplusplus
}
#endif
