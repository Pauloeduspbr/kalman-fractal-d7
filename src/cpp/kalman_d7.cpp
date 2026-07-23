//+------------------------------------------------------------------+
//| kalman_d7.cpp                                                    |
//| Engine C++ do "Kalman D7" — porte 1:1 do Pine v6 de et20tradeview|
//|                                                                  |
//| Mapa Pine -> C++ (source.pine e a fonte da verdade):             |
//|   linhas 32-40  pine_ema(src,len)     -> pine_ema_step()         |
//|   linhas 43-44  clamp(x,a,b)          -> pine_clamp()            |
//|   linhas 48-49  ema1/ema2             -> bloco 1 do loop         |
//|   linhas 63-79  calc_kalman(...)      -> kalman_step()           |
//|   linhas 88-116 ramo base             -> bloco 3 do loop         |
//|   linhas 123-151 ramo rapido          -> bloco 4 do loop         |
//+------------------------------------------------------------------+
#include "kalman_d7.h"
#include <cmath>

namespace {

//--- qlen do Pine (linha 16): lookback fixo da RMA curta (Q)
constexpr int    kQLen      = 5;
//--- ta.atr(14) do Pine (linhas 91 e 126)
constexpr int    kAtrLen    = 14;
//--- piso de volatilidade: math.max(vol_base, 1e-6)
constexpr double kVolFloor  = 1e-6;
//--- termo anti-divisao-por-zero do k_gain (linha 70)
constexpr double kGainEps   = 1e-10;

inline bool is_na(double x)              { return x != x; }              // NaN
inline double nz(double x, double d)     { return is_na(x) ? d : x; }    // nz() do Pine

//--- math.max do Pine PROPAGA na — std::max nao faz isso com NaN
inline double pine_max(double a, double b)
{
   if(is_na(a) || is_na(b)) return NAN;
   return (a > b) ? a : b;
}

//--- clamp(x,a,b) = math.min(math.max(x,a),b)   (Pine, linhas 43-44)
inline double pine_clamp(double x, double a, double b)
{
   double v = (x > a) ? x : a;
   return (v < b) ? v : b;
}

//--- pine_ema: alpha = 2/(len+1); sum := alpha*src + (1-alpha)*nz(sum[1])
//    len fracionario (0.5) => alpha > 1: o EMA oscila em torno do preco.
//    E intencional no original ("fractional EMA"), nao clampar.
inline double pine_ema_step(double src, double prev_out, double length)
{
   const double alpha = 2.0 / (length + 1.0);
   return alpha * src + (1.0 - alpha) * nz(prev_out, 0.0);
}

//--- ta.tr(true): na primeira barra vira high-low (nao ha close anterior)
inline double true_range(const double *h, const double *l, const double *c, int i)
{
   if(i <= 0) return h[0] - l[0];

   const double hl = h[i] - l[i];
   const double hc = std::fabs(h[i] - c[i - 1]);
   const double lc = std::fabs(l[i] - c[i - 1]);

   double m = hl;
   if(hc > m) m = hc;
   if(lc > m) m = lc;
   return m;
}

//--- ta.rma sobre uma serie ja materializada em buffer.
//    alpha = 1/length; semente = ta.sma(length). Enquanto nao houver
//    `length` valores nao-na, o resultado e na.
double rma_step(const double *x, const double *rma_buf, int i, int length)
{
   const double prev = (i > 0) ? rma_buf[i - 1] : NAN;

   if(!is_na(prev))
   {
      const double alpha = 1.0 / length;
      return alpha * x[i] + (1.0 - alpha) * prev;
   }

   if(i + 1 < length) return NAN;

   double sum = 0.0;
   for(int k = i - length + 1; k <= i; ++k)
   {
      if(is_na(x[k])) return NAN;   // ta.sma propaga na da janela
      sum += x[k];
   }
   return sum / length;
}

//--- ta.atr(length) = ta.rma(ta.tr(true), length). O TR e recalculado
//    sob demanda (nao e recorrente), evitando mais um buffer.
double atr_step(const double *h, const double *l, const double *c,
                const double *atr_buf, int i, int length)
{
   const double prev = (i > 0) ? atr_buf[i - 1] : NAN;
   const double tr   = true_range(h, l, c, i);

   if(!is_na(prev))
   {
      const double alpha = 1.0 / length;
      return alpha * tr + (1.0 - alpha) * prev;
   }

   if(i + 1 < length) return NAN;

   double sum = 0.0;
   for(int k = i - length + 1; k <= i; ++k)
      sum += true_range(h, l, c, k);
   return sum / length;
}

//--- calc_kalman do Pine (linhas 63-79), incluindo o caminho em que
//    k_gain e na e o estado NAO e atualizado.
struct KalmanOut { double state; double cov; };

KalmanOut kalman_step(double src, double p_state, double p_cv,
                      double R_raw, double Q_raw, double res_var,
                      double q_ratio, double gate_mult)
{
   const double q_process = pine_clamp(nz(Q_raw, 0.1), 0.001, 10.0) * q_ratio;

   const double r_dynamic_floor = res_var * gate_mult;             // na se res_var na
   const double r_adaptive      = pine_max(nz(R_raw, 1.0), r_dynamic_floor);

   const double current_p_cov = p_cv + q_process;
   const double k_gain        = current_p_cov / (current_p_cov + r_adaptive + kGainEps);

   KalmanOut out;
   out.state = nz(p_state, src);
   out.cov   = current_p_cov;

   if(!is_na(k_gain))
   {
      out.state = out.state + k_gain * (src - out.state);
      out.cov   = (1.0 - k_gain) * current_p_cov;
   }
   return out;
}

} // namespace

//+------------------------------------------------------------------+
int __stdcall KalmanD7Version(void)
{
   return KALMAN_D7_ABI_VERSION;
}

//+------------------------------------------------------------------+
int __stdcall KalmanD7Calculate(
   const double *src, const double *high, const double *low, const double *cls,
   double *ema1, double *ema2, double *atr,
   double *kf_b, double *pcov_b, double *rvar_b, double *rmaR_b, double *rmaQ_b, double *smooth_b,
   double *kf_s, double *pcov_s, double *rvar_s, double *rmaR_s, double *rmaQ_s, double *smooth_s,
   int rates_total, int start,
   double factor1, double factor2,
   int r_ratio_b, double q_ratio_b, double r_gate_b,
   int r_ratio_s, double q_ratio_s, double r_gate_s)
{
   //--- fail-fast na fronteira
   const void *ptrs[] = { src, high, low, cls, ema1, ema2, atr,
                          kf_b, pcov_b, rvar_b, rmaR_b, rmaQ_b, smooth_b,
                          kf_s, pcov_s, rvar_s, rmaR_s, rmaQ_s, smooth_s };
   for(unsigned n = 0; n < sizeof(ptrs) / sizeof(ptrs[0]); ++n)
      if(ptrs[n] == nullptr) return -1;

   if(rates_total <= 0)                 return -1;
   if(r_ratio_b < 1 || r_ratio_s < 1)   return -1;

   //--- Pine: input.float(minval=0.1) nos dois factors
   if(factor1 < 0.1) factor1 = 0.1;
   if(factor2 < 0.1) factor2 = 0.1;

   if(start < 0) start = 0;
   if(start >= rates_total) return rates_total;

   for(int i = start; i < rates_total; ++i)
   {
      const bool first = (i == 0);

      //--- 1. EMAs fracionarios encadeados (Pine, linhas 48-49)
      ema1[i] = pine_ema_step(src[i],  first ? NAN : ema1[i - 1], factor1);
      ema2[i] = pine_ema_step(ema1[i], first ? NAN : ema2[i - 1], factor2);

      const double meas = ema2[i];   // medida entregue ao Kalman

      //--- 2. ta.atr(14) e piso de volatilidade (linhas 91-92 / 126-127)
      atr[i] = atr_step(high, low, cls, atr, i, kAtrLen);
      const double vol_base = pine_max(atr[i], kVolFloor);

      //--- 3. ramo BASE ------------------------------------------------
      {
         // var float kf_stateb = na  ->  NaN na primeira barra
         const double prev_state = first ? NAN : kf_b[i - 1];
         // var float p_covb = 1.0
         const double prev_cov   = first ? 1.0 : pcov_b[i - 1];

         const double residual = meas - nz(prev_state, meas);
         rvar_b[i] = (residual * residual) / (vol_base * vol_base);   // na se vol_base na

         rmaR_b[i] = rma_step(rvar_b, rmaR_b, i, r_ratio_b);
         rmaQ_b[i] = rma_step(rvar_b, rmaQ_b, i, kQLen);

         const KalmanOut k = kalman_step(meas, prev_state, prev_cov,
                                         nz(rmaR_b[i], 1.0), nz(rmaQ_b[i], 0.1),
                                         rvar_b[i], q_ratio_b, r_gate_b);
         kf_b[i]   = k.state;
         pcov_b[i] = k.cov;

         //--- pine_ema(kf_stateb, 3)  (linha 116)
         smooth_b[i] = pine_ema_step(kf_b[i], first ? NAN : smooth_b[i - 1], 3.0);
      }

      //--- 4. ramo RAPIDO ---------------------------------------------
      {
         const double prev_state = first ? NAN : kf_s[i - 1];
         const double prev_cov   = first ? 1.0 : pcov_s[i - 1];

         const double residual = meas - nz(prev_state, meas);
         rvar_s[i] = (residual * residual) / (vol_base * vol_base);

         rmaR_s[i] = rma_step(rvar_s, rmaR_s, i, r_ratio_s);
         rmaQ_s[i] = rma_step(rvar_s, rmaQ_s, i, kQLen);

         const KalmanOut k = kalman_step(meas, prev_state, prev_cov,
                                         nz(rmaR_s[i], 1.0), nz(rmaQ_s[i], 0.1),
                                         rvar_s[i], q_ratio_s, r_gate_s);
         kf_s[i]   = k.state;
         pcov_s[i] = k.cov;

         //--- pine_ema(kf_states, 5)  (linha 151)
         smooth_s[i] = pine_ema_step(kf_s[i], first ? NAN : smooth_s[i - 1], 5.0);
      }
   }

   return rates_total;
}
