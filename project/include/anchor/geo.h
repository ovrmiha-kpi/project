#ifndef ANCHOR_GEO_H
#define ANCHOR_GEO_H

#ifdef __cplusplus
extern "C" {
#endif

double anchor_haversine_m(double lat1, double lon1, double lat2, double lon2);

/* Returns index of nearest point, or -1 if n==0. Writes distance to *out_m if non-NULL. */
int anchor_nearest(double lat, double lon, const double *lats, const double *lons, int n,
                   double *out_m);

#ifdef __cplusplus
}
#endif

#endif /* ANCHOR_GEO_H */
