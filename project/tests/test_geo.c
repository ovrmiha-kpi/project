#include "anchor/geo.h"

#include <math.h>
#include <stdio.h>

static int failures = 0;

static void expect_near(const char *name, double got, double want, double eps) {
  if (fabs(got - want) > eps) {
    printf("FAIL %s: got %.3f want %.3f\n", name, got, want);
    failures++;
  } else {
    printf("OK   %s\n", name);
  }
}

/* Separate main is in test_rules when linked together - use one test runner file instead */
int test_geo(void) {
  /* ~111.2 km per degree lat */
  double d = anchor_haversine_m(54.0, 18.0, 54.0, 18.01);
  expect_near("lon 0.01 deg ~650-700m", d, 650.0, 80.0);
  return failures;
}
