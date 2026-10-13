/*
** camera.h — fixed cameras + free-fly camera state (yaw/pitch/eye).
** Pure C (depends only on math3d + libm). Unit-testable.
*/

#ifndef CAMERA_H
#define CAMERA_H

#include "math3d.h"

#define CAM_FIXED_COUNT 4
#define CAM_FLY_INDEX   CAM_FIXED_COUNT     /* free-fly, one past the fixed cams */
#define CAM_TOTAL       (CAM_FIXED_COUNT + 1)

void cam_init(void);
int  cam_count(void);
const char *cam_name(int i);               /* "Persp".."Fly" */

/* View matrix for a camera index (fixed or free-fly), column-major 16. */
void cam_build_view(float m[16], int cam);

/* free-fly controls */
void cam_fly_look(float dx, float dy);     /* radians; pitch clamped to +-89 deg */
v3   cam_fly_dir(void);                    /* unit forward vector (world +Y up) */
v3   cam_fly_right(void);                  /* unit right vector */
v3   cam_fly_eye(void);
void cam_fly_set_eye(v3 e);

#endif /* CAMERA_H */