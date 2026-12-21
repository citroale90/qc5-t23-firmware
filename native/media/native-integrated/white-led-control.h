/* SPDX-License-Identifier: GPL-2.0-only */
#include <linux/gpio.h>
#include <sys/ioctl.h>
static int set_light(unsigned on)
{
 if(on>1)return 0;
 for(unsigned chip=0;chip<64;chip++){
  char path[64];snprintf(path,sizeof path,"/dev/gpiochip%u",chip);
  int fd=open(path,O_RDWR|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK);if(fd<0)continue;
  struct stat st;struct gpiochip_info info={0};
  if(fstat(fd,&st)||!S_ISCHR(st.st_mode)||ioctl(fd,GPIO_GET_CHIPINFO_IOCTL,&info)||
     info.lines!=1||memcmp(info.label,"qc5-white-led",sizeof "qc5-white-led")){close(fd);continue;}
  struct gpio_v2_line_request request={0};request.num_lines=1;request.offsets[0]=0;
  memcpy(request.consumer,"qc5-webui",sizeof "qc5-webui");
  request.config.flags=GPIO_V2_LINE_FLAG_OUTPUT;request.config.num_attrs=1;
  request.config.attrs[0].attr.id=GPIO_V2_LINE_ATTR_ID_OUTPUT_VALUES;
  request.config.attrs[0].attr.values=on;request.config.attrs[0].mask=1;
  int got=ioctl(fd,GPIO_V2_GET_LINE_IOCTL,&request);close(fd);
  if(got||request.fd<0)return 0;
  struct gpio_v2_line_values value={.mask=1};
  int ok=!ioctl(request.fd,GPIO_V2_LINE_GET_VALUES_IOCTL,&value)&&value.bits==on;
  close(request.fd);return ok;
 }
 return 0;
}
