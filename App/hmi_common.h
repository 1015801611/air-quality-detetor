/**
 * @file    hmi_common.h
 * @brief   公共 UI 组件头文件 (状态栏)
 * @author  Brav
 * @date    2025-11-25
 */
#ifndef _HMI_COMMON_H_
#define _HMI_COMMON_H_

/**
 * @brief 初始化状态栏
 * @note  绘制背景、静态分割线，并强制刷新所有图标
 */
void DisplayStatusBar_Init(void);

/**
 * @brief 更新状态栏数据
 * @note  检查时间、WiFi、电池状态变化，仅重绘变动部分
 */
void DisplayStatusBar_Update(void);

#endif /* _HMI_COMMON_H_ */