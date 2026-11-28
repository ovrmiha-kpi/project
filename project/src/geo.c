#include "anchor/geo.h"

#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static double deg2rad(double d) { return d * (M_PI / 180.0); }

double anchor_haversine_m(double lat1, double lon1, double lat2, double lon2) {
  const double R = 6371000.0;
  double p1 = deg2rad(lat1);
  double p2 = deg2rad(lat2);
  double dp = deg2rad(lat2 - lat1);
  double dl = deg2rad(lon2 - lon1);
  double a = sin(dp / 2) * sin(dp / 2) + cos(p1) * cos(p2) * sin(dl / 2) * sin(dl / 2);
  double c = 2 * atan2(sqrt(a), sqrt(1 - a));
  return R * c;
}

int anchor_nearest(double lat, double lon, const double *lats, const double *lons, int n,
                   double *out_m) {
  int best = -1;
  double best_d = 0.0;
  int i;
  if (!lats || !lons || n <= 0) {
    if (out_m) *out_m = -1.0;
    return -1;
  }
  for (i = 0; i < n; i++) {
    double d = anchor_haversine_m(lat, lon, lats[i], lons[i]);
    if (best < 0 || d < best_d) {
      best = i;
      best_d = d;
    }
  }
  if (out_m) *out_m = best_d;
  return best;
}
