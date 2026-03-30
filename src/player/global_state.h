#ifndef GLOBAL_STATE_H
#define GLOBAL_STATE_H

struct DownloadStatus {
    int  percent        = 0;
    bool isDownloading  = false;
    char currentFileName[64] = "";
};

extern DownloadStatus dlStatus;
static const String domain = "http://192.168.1.175";

#endif
