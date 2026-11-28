#include "anchor/models.h"

#include <string.h>

const char *anchor_alert_code_str(AnchorAlertCode code) {
  switch (code) {
    case ANCHOR_ALERT_JAMMING:
      return "JAMMING";
    case ANCHOR_ALERT_SPOOFING_SIGNAL:
      return "SPOOFING_SIGNAL";
    case ANCHOR_ALERT_AIS_SPOOF:
      return "AIS_SPOOF";
    case ANCHOR_ALERT_SAR_DARK:
      return "SAR_DARK";
    case ANCHOR_ALERT_INTEGRITY_DEGRADED:
      return "INTEGRITY_DEGRADED";
    case ANCHOR_ALERT_CLEAR:
      return "CLEAR";
    default:
      return "UNKNOWN";
  }
}

const char *anchor_severity_str(AnchorSeverity sev) {
  switch (sev) {
    case ANCHOR_SEV_INFO:
      return "info";
    case ANCHOR_SEV_MEDIUM:
      return "medium";
    case ANCHOR_SEV_HIGH:
      return "high";
    case ANCHOR_SEV_CRITICAL:
      return "critical";
    default:
      return "info";
  }
}

const char *anchor_osnma_str(AnchorOsnmaStatus st) {
  switch (st) {
    case ANCHOR_OSNMA_AUTHENTICATED:
      return "AUTHENTICATED";
    case ANCHOR_OSNMA_UNAUTHENTICATED:
      return "UNAUTHENTICATED";
    case ANCHOR_OSNMA_UNKNOWN:
      return "UNKNOWN";
    case ANCHOR_OSNMA_FAILED:
      return "FAILED";
    default:
      return "UNKNOWN";
  }
}

AnchorOsnmaStatus anchor_osnma_from_str(const char *s) {
  if (!s) return ANCHOR_OSNMA_UNKNOWN;
  if (strcmp(s, "AUTHENTICATED") == 0) return ANCHOR_OSNMA_AUTHENTICATED;
  if (strcmp(s, "UNAUTHENTICATED") == 0) return ANCHOR_OSNMA_UNAUTHENTICATED;
  if (strcmp(s, "FAILED") == 0) return ANCHOR_OSNMA_FAILED;
  return ANCHOR_OSNMA_UNKNOWN;
}
