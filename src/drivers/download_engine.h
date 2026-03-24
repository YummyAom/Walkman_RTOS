#ifndef DOWNLOAD_ENGINE_H
#define DOWNLOAD_ENGINE_H

#include <Arduino.h>
#include "./player/global_state.h"

/**
 * @brief ฟังก์ชันหลักในการดาวน์โหลดไฟล์จาก URL ลงสู่ SD Card
 * @param url ลิงก์ตรงของไฟล์เสียง (Direct Stream URL)
 * @param filename ชื่อไฟล์ที่จะบันทึกใน SD Card (รวม Path เช่น /music/song.mp3)
 */
void downloadFile(String url, String filename);

/**
 * @brief Task สำหรับจัดการ Workflow ตั้งแต่คุยกับ Cloud จนถึงสั่งดาวน์โหลด
 * @param param รับค่า URL YouTube ที่ส่งมาจาก Web Server (ต้องเป็น String*)
 */
void downloadWorkflowTask(void *param);
void downloadEngineInit();
#endif