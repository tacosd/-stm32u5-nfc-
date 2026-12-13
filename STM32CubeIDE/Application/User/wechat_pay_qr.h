#ifndef APPLICATION_USER_WECHAT_PAY_QR_H_
#define APPLICATION_USER_WECHAT_PAY_QR_H_

#include "../../../Middlewares/lvgl-9.2.2/lvgl.h"
#include <stdint.h>

#define WECHAT_PAY_QR_WIDTH 184U
#define WECHAT_PAY_QR_HEIGHT 184U

extern const lv_image_dsc_t wechat_pay_qr_img;
extern const uint16_t wechat_pay_qr_pixels[WECHAT_PAY_QR_WIDTH * WECHAT_PAY_QR_HEIGHT];

#endif /* APPLICATION_USER_WECHAT_PAY_QR_H_ */
