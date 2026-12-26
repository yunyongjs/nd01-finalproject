#ifndef ND01_APP_H
#define ND01_APP_H

#ifdef __cplusplus
extern "C" {
#endif

/* Open display, start IMU / game / sfx tasks. Returns after creation. */
void app_start(void);

#ifdef __cplusplus
}
#endif

#endif /* ND01_APP_H */
