#ifndef _HMI_MAINPAGE_H_
#define _HMI_MAINPAGE_H_

// [修复] 拆分为初始化和更新两个函数
void DisplayMainpage_Init(void);   // 画静态图标
void DisplayMainpage_Update(void); // 画动态数据

#endif