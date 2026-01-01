// Copyright 2020 Fuzhou Rockchip Electronics Co., Ltd. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <assert.h>
#include <fcntl.h>
#include <getopt.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>
#include "rga/im2d.h"
#include "rga/rga.h"

#include <sys/ioctl.h> 
#include<sys/stat.h>  
#include <sys/socket.h>
#include <arpa/inet.h>

#include<termios.h> 
#include<errno.h>

#include "common/sample_common.h"
//#include "common/FireDetect.h"
#include "librtsp/rtsp_demo.h"
#include "rkmedia_api.h"
#include "rkmedia_venc.h"
#include "common/rknn_api.h"
#include "ssd.h"

typedef unsigned long       DWORD;
typedef unsigned char       BYTE;
typedef unsigned short      WORD;
typedef long LONG;

#define  RKAIQ  1
#define  IMGWID 1920 //720
#define  IMGHEI 1080 //576
#define  AIWID  256
#define  AIHEI  256
#define  SERVERPORT 8119	
#define  MAXCLIENT 10
#define FALSE  -1  
#define TRUE   0

typedef struct rga_arg_s {
  RK_U32 u32SrcWidth;
  RK_U32 u32SrcHeight;
  RK_U32 u32RgaX;
  RK_U32 u32RgaY;
  RK_U32 u32RgaWidth;
  RK_U32 u32RgaHeight;
  RK_U32 u32Mode;
} rga_arg_t;

typedef struct FIREBLOB{
	int area;
	int xmin;
	int ymin;
	int xmax;
	int ymax;
	int width;
	int height;
	int perimeter;
}BlobInfo;

typedef struct tagBITMAPFILEHEADER{
	WORD bfType;
	DWORD bfSize;
	WORD bfReserved1;
	WORD bfReserved2;
	DWORD bfOffBits;
} BITMAPFILEHEADER;


typedef struct tagBITMAPINFOHEADER{
	DWORD biSize;
	LONG biWidth;
	LONG biHeight;
	WORD biPlanes;
	WORD biBitCount;
	DWORD biCompression;
	DWORD biSizeImage;
	LONG biXPelsPerMeter;
	LONG biYPelsPerMeter;
	DWORD biClrUsed;
	DWORD biClrImportant;
}BITMAPINFOHEADER;


typedef struct tagRGBQUAD
{
	BYTE rgbBlue;
	BYTE rgbGreen;
	BYTE rgbRed;
	BYTE rgbReserved;
} RGBQUAD;


typedef struct tagBITMAPINFO {
	BITMAPINFOHEADER bmiHeader;
	RGBQUAD bmiColors[1];
} BITMAPINFO;



rtsp_demo_handle g_rtsplive = NULL;
static rtsp_session_handle g_rtsp_session;
static bool quit = false;
rga_arg_t g_rga;
RK_U32 g_uShutter = 5, g_uGain = 2;
bool g_bCanCopy = true;
//fire detect param
int    min_area = 1000;
int    max_area = 10000;
int    gs_nFireGrade = 0;

int gs_nOffX = 0;
int gs_nOffY = 0;
int num_mask_region = 0;
unsigned short    gs_nMaskTx[10] = { 0 };
unsigned short    gs_nMaskTy[10] = { 0 };
unsigned short    gs_nMaskBx[10] = { 0 };
unsigned short    gs_nMaskBy[10] = { 0 };
unsigned short    gs_nSensitive = 200;
unsigned short    gs_nAutoReset = 0;
int nAlarmTimeCount = 0;

int gs_nSocket = -1;
int gs_nClientSocket[MAXCLIENT];

int    gs_fd = 0;  //com port

bool   gs_fire = false;

MEDIA_BUFFER proc_mb = NULL;
MEDIA_BUFFER cv_mb = NULL;
MEDIA_BUFFER rs_mb = NULL;

//need to modify//
/* add 5 detect area */

static void sigterm_handler(int sig) {
  fprintf(stderr, "signal %d\n", sig);
  quit = true;
}

// not set buffer 0x00000000 before draw
static IM_STATUS RGA_Rect_draw2(rga_buffer_t buf, RK_U32 x, RK_U32 y,
                                RK_U32 width, RK_U32 height,
                                RK_U32 line_pixel) {
  im_rect rect_up = {x, y, width, line_pixel};
  im_rect rect_buttom = {x, y + height - line_pixel, width, line_pixel};
  im_rect rect_left = {x, y, line_pixel, height};
  im_rect rect_right = {x + width - line_pixel, y, line_pixel, height};
  IM_STATUS STATUS = imfill(buf, rect_up, 0x00ff0000);
  STATUS |= imfill(buf, rect_buttom, 0x00ff0000);
  STATUS |= imfill(buf, rect_left, 0x00ff0000);
  STATUS |= imfill(buf, rect_right, 0x00ff0000);
  return STATUS;
}

static IM_STATUS RGA_Clear_Rect(rga_buffer_t buf, RK_U32 width, RK_U32 height) {
  im_rect rect_all = {0, 0, width, height};
  IM_STATUS STATUS = imfill(buf, rect_all, 0x00000000);
  return STATUS;
}

/*******************************************************************
* function                UART_Open
*******************************************************************/
int UART_Open(int fd, char* port)
{

	fd = open(port, O_RDWR | O_NOCTTY | O_NDELAY);
	if (FALSE == fd)
	{
		printf("Can't Open Serial Port!\n");
		return(FALSE);
	}                        
	if (fcntl(fd, F_SETFL, 0) < 0)
	{
		printf("fcntl failed!\n");
		return(FALSE);
	}
	else
	{
		printf("fcntl=%d\n", fcntl(fd, F_SETFL, 0));
	}
	/*if (0 == isatty(STDIN_FILENO))
	{
		printf("standard input is not a terminal device\n");
		return(FALSE);
	}
	else
	{
		printf("isatty success!\n");
	}*/
	printf("fd->open=%d\n", fd);
	return fd;
}
/*******************************************************************
* function                UART_Close
*******************************************************************/

void UART_Close(int fd)
{
	close(fd);
}

/*******************************************************************
* function                UART_Set
*******************************************************************/
int UART_Set(int fd, int speed, int flow_ctrl, int databits, int stopbits, int parity)
{

	int   i;
	int   status;
	int   speed_arr[] = { B115200, B19200, B9600, B4800, B2400, B1200, B300 };
	int   name_arr[] = { 115200, 19200, 9600, 4800, 2400, 1200, 300 };

	struct termios options;

	if (tcgetattr(fd, &options) != 0)
	{
		perror("SetupSerial 1");
		return(FALSE);
	}

	for (i = 0; i < sizeof(speed_arr) / sizeof(int); i++)
	{
		if (speed == name_arr[i])
		{
			cfsetispeed(&options, speed_arr[i]);
			cfsetospeed(&options, speed_arr[i]);
		}
	}

	options.c_cflag |= CLOCAL;

	options.c_cflag |= CREAD;

	switch (flow_ctrl)
	{

	case 0: 
		options.c_cflag &= ~CRTSCTS;
		break;

	case 1:
		options.c_cflag |= CRTSCTS;
		break;
	case 2: 
		options.c_cflag |= IXON | IXOFF | IXANY;
		break;
	}
	  
	options.c_cflag &= ~CSIZE;
	switch (databits)
	{
	case 5:
		options.c_cflag |= CS5;
		break;
	case 6:
		options.c_cflag |= CS6;
		break;
	case 7:
		options.c_cflag |= CS7;
		break;
	case 8:
		options.c_cflag |= CS8;
		break;
	default:
		fprintf(stderr, "Unsupported data size\n");
		return (FALSE);
	}

	switch (parity)
	{
	case 'n':
	case 'N': 
		options.c_cflag &= ~PARENB;
		options.c_iflag &= ~INPCK;
		break;
	case 'o':
	case 'O':    
		options.c_cflag |= (PARODD | PARENB);
		options.c_iflag |= INPCK;
		break;
	case 'e':
	case 'E':
		options.c_cflag |= PARENB;
		options.c_cflag &= ~PARODD;
		options.c_iflag |= INPCK;
		break;
	case 's':
	case 'S':   
		options.c_cflag &= ~PARENB;
		options.c_cflag &= ~CSTOPB;
		break;
	default:
		fprintf(stderr, "Unsupported parity\n");
		return (FALSE);
	}
	switch (stopbits)
	{
	case 1:
		options.c_cflag &= ~CSTOPB; break;
	case 2:
		options.c_cflag |= CSTOPB; break;
	default:
		fprintf(stderr, "Unsupported stop bits\n");
		return (FALSE);
	}

	options.c_oflag &= ~OPOST;

	options.c_lflag &= ~(ICANON | ECHO | ECHOE | ISIG);

	////
	//options.c_iflag &= ~(BRKINT | ICRNL | INPCK | ISTRIP | IXON);

	//options.c_cflag |= CLOCAL | CREAD;

	options.c_cc[VTIME] = 1; 
	options.c_cc[VMIN] = 1; 
 
	tcflush(fd, TCIFLUSH);

	if (tcsetattr(fd, TCSANOW, &options) != 0)
	{
		perror("com set error!\n");
		return (FALSE);
	}
	return (TRUE);
}
/*******************************************************************
* function                UART_Init()
*******************************************************************/
int UART_Init(int fd, int speed, int flow_ctrl, int databits, int stopbits, int parity)
{
	int err;
	if (UART_Set(fd, speed, flow_ctrl, databits, stopbits, parity) == FALSE)
	{
		return FALSE;
	}
	else
	{
		return  TRUE;

	}
}

/*******************************************************************
*function                  UART_Recv
*******************************************************************/
int UART_Recv(int fd, char *rcv_buf, int data_len)
{
	int len, fs_sel;
	fd_set fs_read;

	struct timeval time;

	FD_ZERO(&fs_read);
	FD_SET(fd, &fs_read);

	time.tv_sec = 5;
	time.tv_usec = 0;

	fs_sel = select(fd + 1, &fs_read, NULL, NULL, &time);
	if (fs_sel)
	{
		len = read(fd, rcv_buf, data_len);
		return len;
	}
	else
	{
		return FALSE;
	}
}
/********************************************************************
* function                UART_Send
*******************************************************************/
int UART_Send(int fd, char *send_buf, int data_len)
{
	int len = 0;

	len = write(fd, send_buf, data_len);
	if (len == data_len)
	{
		return len;
	}
	else
	{

		tcflush(fd, TCOFLUSH);
		return FALSE;
	}

}

int ReadINI()
{
	char line[100];
	FILE *fp;
	int nX, nY, i;
	fp = fopen("config.ini", "r");
	if (fp == NULL)
		return 0;//
	//shutter and gain
	if (fgets(line, 100, fp) != NULL)
	{
		g_uShutter = atoi(line);
	}
	if (fgets(line, 100, fp) != NULL)
	{
		g_uGain = atoi(line);
	}
	printf("shutter = %d, gain = %d\n", g_uShutter, g_uGain);

	//偏移量
	if (fgets(line, 100, fp) != NULL)
	{
		gs_nOffX = atoi(line);
	}
	if (fgets(line, 100, fp) != NULL)
	{
		gs_nOffY = atoi(line);
	}
	printf("OffX = %d, OffY = %d\n", gs_nOffX, gs_nOffY);

	//灵敏度
	if (fgets(line, 100, fp) != NULL)
	{
		gs_nSensitive = atoi(line);
	}
	printf("Sensitive = %d\n", gs_nSensitive);
	//探测灵敏度
	if (fgets(line, 100, fp) != NULL)
	{
		gs_nFireGrade = atoi(line);
		if (gs_nFireGrade>4)
			gs_nFireGrade = 4;
		if (gs_nFireGrade<0)
			gs_nFireGrade = 0;
	}
	printf("FireGrade = %d\n", gs_nFireGrade);

	if (fgets(line, 100, fp) != NULL)
	{
		gs_nAutoReset = atoi(line);
	}
	gs_nAutoReset = gs_nAutoReset & 0x01;
	printf("gs_nAutoReset = %d\n", gs_nAutoReset);

	if (fgets(line, 100, fp) != NULL)
	{
		min_area = atoi(line);
	}
	printf("min_area = %d\n", min_area);
	if (fgets(line, 100, fp) != NULL)
	{
		max_area = atoi(line);
	}
	printf("max_area = %d\n", max_area);

	//屏蔽区域	

	if (fgets(line, 100, fp) != NULL)
	{
		num_mask_region = atoi(line);
		if (num_mask_region>10)
		{
			num_mask_region = 10;
		}
		printf("num of mask area: %d \n", num_mask_region);
	}
	for (i = 0; i<num_mask_region; i++)
	{
		if (fgets(line, 100, fp) != NULL)
		{
			gs_nMaskTx[i] = atoi(line);
		}
		if (fgets(line, 100, fp) != NULL)
		{
			gs_nMaskTy[i] = atoi(line);
		}
		if (fgets(line, 100, fp) != NULL)
		{
			gs_nMaskBx[i] = atoi(line);
		}
		if (fgets(line, 100, fp) != NULL)
		{
			gs_nMaskBy[i] = atoi(line);
		}
		printf("mask area: %d %d %d %d\n", gs_nMaskTx[i], gs_nMaskTy[i], gs_nMaskBx[i], gs_nMaskBy[i]);
	}

	fclose(fp);
	return 1;//
}

int WriteINI()
{
	FILE *fp;
	int i;
	fp = fopen("config.ini", "w");
	if (fp == NULL)
	{
		printf("Open ini file failed!");
		return 0;
	}
	fprintf(fp, "%d\n", g_uShutter);
	fprintf(fp, "%d\n", g_uGain);
	//偏移量
	fprintf(fp, "%d\n", gs_nOffX);
	fprintf(fp, "%d\n", gs_nOffY);
	//灵敏度gs_nSensitive
	fprintf(fp, "%d\n", gs_nSensitive);
	fprintf(fp, "%d\n", gs_nFireGrade);
	fprintf(fp, "%d\n", gs_nAutoReset);
	fprintf(fp, "%d\n", min_area);
	fprintf(fp, "%d\n", max_area);

	fprintf(fp, "%d\n", num_mask_region);
	//屏蔽区域
	for (i = 0; i<num_mask_region; i++)
	{
		fprintf(fp, "%d\n", gs_nMaskTx[i]);
		fprintf(fp, "%d\n", gs_nMaskTy[i]);
		fprintf(fp, "%d\n", gs_nMaskBx[i]);
		fprintf(fp, "%d\n", gs_nMaskBy[i]);
	}
	
	fclose(fp);

	sync();
	return 1;
}

int GetIdleSocket()
{
	int i;
	for (i = 0; i < MAXCLIENT; i++)
	{
		if (gs_nClientSocket[i] == -1)
			return i;
	}
	return -1; //all listening sockets have accepted a require
}

/******************************************************************************
* funciton : start StartSocketConnectProcess thread
******************************************************************************/

static void* SocketConnectProc()
{
	struct sockaddr_in client_addr;
	pid_t pid;
	socklen_t addrlen = sizeof(struct sockaddr);
	ssize_t size = 0;
	unsigned char buffer[10], sendBuffer[10] = { 0 };
	unsigned char chSend[5];
	int  iIdleSocket;
	sendBuffer[0] = 0xdd;
	sendBuffer[1] = 0x01;
	sendBuffer[2] = 0x01;
	sendBuffer[3] = 0x0c;

	printf("In multi connect!\n");
	iIdleSocket = GetIdleSocket();
	if (iIdleSocket == -1)
		return NULL;

	gs_nClientSocket[iIdleSocket] = accept(gs_nSocket, (struct sockaddr*)&client_addr, &addrlen);

	if (gs_nClientSocket[iIdleSocket] < 0)
	{
		printf("accept error\n");
        pthread_t socket_thread;
		pthread_create(&socket_thread, NULL, SocketConnectProc,NULL);
		return NULL;
	}
	else
	{
		pthread_t socket_thread;
		pthread_create(&socket_thread, NULL, SocketConnectProc, NULL);
		printf("client accepted!\n");
	}

	while (!quit)
	{
		size = read(gs_nClientSocket[iIdleSocket], buffer, 10);
		if (size == 0)
		{
			printf("client closed!\n");
			break;
		}
		if (buffer[0] != 0xdd)
		{
			continue;
		}
		if (buffer[1] == 0x01)
		{
			chSend[0] = 0xfc;
			chSend[1] = 0x31;
			chSend[2] = 0x43;  //reset
			chSend[3] = (chSend[0] ^ chSend[1]) ^ chSend[2]; //255-(chSend[0]+chSend[1]+chSend[2])+1;	
			chSend[4] = 0xfe;
			UART_Send(gs_fd, chSend, 5);  //send reset command
			gs_fire = false;
			printf("reset!\n");
		}
		else if (buffer[1] == 0x02) //fire sensitive
		{
			gs_nFireGrade = buffer[2];
			if (gs_nFireGrade  > 4)
				gs_nFireGrade = 4;
			if (gs_nFireGrade  < 0)
				gs_nFireGrade = 0;

			WriteINI();
			printf("fire grade changed to %d\n", gs_nFireGrade);
		}
		else if (buffer[1] == 0x03)//move rectangle right
		{
			gs_nOffX += buffer[2];

			WriteINI();

			//write(gs_nClientSocket[gs_nClientCount], sendBuffer, 4);
		}
		else if (buffer[1] == 0x04)//move rectangle left
		{
			gs_nOffX -= buffer[2];

			WriteINI();

			//write(gs_nClientSocket[gs_nClientCount], sendBuffer, 4);
		}
		else if (buffer[1] == 0x09)//move rectangle down
		{
			gs_nOffY += buffer[2];

			WriteINI();
			//write(gs_nClientSocket[gs_nClientCount], sendBuffer, 4);
		}
		else if (buffer[1] == 0x0a)//move rectangle up
		{
			gs_nOffY -= buffer[2];

			WriteINI();
			//write(gs_nClientSocket[gs_nClientCount], sendBuffer, 4);
		}
		else if (buffer[1] == 0x05)
		{
			gs_nAutoReset = buffer[2];
			WriteINI();
			//write(gs_nClientSocket[gs_nClientCount], sendBuffer, 4);
		}
		else if (buffer[1] == 0x06)
		{
			min_area = buffer[2];
			WriteINI();
			//write(gs_nClientSocket[gs_nClientCount], sendBuffer, 4);
		}
		else if (buffer[1] == 0x07)
		{
			max_area = buffer[2] + buffer[3] * 256;
			//max_area = max_area *100;
			WriteINI();
			//write(gs_nClientSocket[gs_nClientCount], sendBuffer, 4);
		}
		else if (buffer[1] == 0x08)
		{
			gs_nAutoReset = (buffer[2] & 0x01);

			WriteINI();
			//write(gs_nClientSocket[gs_nClientCount], sendBuffer, 4);
		}
		else if (buffer[1] == 0x0b)
		{
			gs_nSensitive = 1000;

			WriteINI();
			//write(gs_nClientSocket[gs_nClientCount], sendBuffer, 4);
		}
		else if (buffer[1] == 0x0c)
		{
			gs_nSensitive = 2000;

			WriteINI();
			//write(gs_nClientSocket[gs_nClientCount], sendBuffer, 4);
		}
		else if (buffer[1] == 0x0d)
		{
			gs_nSensitive = 3000;

			WriteINI();
			//write(gs_nClientSocket[gs_nClientCount], sendBuffer, 4);
		}
		else if (buffer[1] == 0x0e)
		{
			gs_nSensitive = 4000;

			WriteINI();
			//write(gs_nClientSocket[gs_nClientCount], sendBuffer, 4);
		}
		else if (buffer[1] == 0x1a)
		{
			gs_nSensitive = buffer[2];
			gs_nSensitive = gs_nSensitive * 100;

			WriteINI();
			//write(gs_nClientSocket[gs_nClientCount], sendBuffer, 4);
		}
		else if (buffer[1] == 0x13)
		{
			gs_nAutoReset = 1;

			WriteINI();
			//write(gs_nClientSocket[gs_nClientCount], sendBuffer, 4);
		}
		else if (buffer[1] == 0x14)
		{
			gs_nAutoReset = 0;

			WriteINI();
			//write(gs_nClientSocket[gs_nClientCount], sendBuffer, 4);
		}
		else if (buffer[1] == 0xfb)
		{
			//reset();
			//nFrameCount = 0;
			chSend[0] = 0xfc;
			chSend[1] = 0x31;
			chSend[2] = 0x43;  //reset
			chSend[3] = (chSend[0] ^ chSend[1]) ^ chSend[2]; //255-(chSend[0]+chSend[1]+chSend[2])+1;	
			chSend[4] = 0xfe;
			UART_Send(gs_fd, chSend, 5);  //send reset command
			gs_fire = false;

			system("reboot");
		}
		else if (buffer[1] == 0x11)
		{
			if (num_mask_region<10)
			{
				if (buffer[2] == 8)
				{
					gs_nMaskTx[num_mask_region] = buffer[4] * 256 + buffer[3];
					gs_nMaskTy[num_mask_region] = buffer[6] * 256 + buffer[5];
					gs_nMaskBx[num_mask_region] = buffer[8] * 256 + buffer[7];
					gs_nMaskBy[num_mask_region] = buffer[10] * 256 + buffer[9];
					num_mask_region++;
					WriteINI();
				}
			}

		}
		else if (buffer[1] == 0x12)
		{
			num_mask_region = 0;
		}
	}
	close(gs_nClientSocket[iIdleSocket]);
	gs_nClientSocket[iIdleSocket] = -1;
    pthread_t socket_thread;
	pthread_create(&socket_thread, NULL, SocketConnectProc,NULL);

	return 0;
}

int crossrect(BlobInfo src1)
{
	int result = 0;
	int xa1, xa2, ya1, ya2;
	int xb1, xb2, yb1, yb2;
	int cond1, cond2, i;
	int condd1, condd2;
	
	for (i = 0; i<num_mask_region; i++)
	{
		xa1 = src1.xmin;
		ya1 = src1.ymin;
		xa2 = src1.xmin + src1.width;
		ya2 = src1.ymin + src1.height;

		xb1 = gs_nMaskTx[i];
		yb1 = gs_nMaskTy[i];
		xb2 = gs_nMaskBx[i];
		yb2 = gs_nMaskBy[i];

		cond1 = xb2 + xb1 - xa2 - xa1;
		if (cond1 < 0)
		{
			cond1 = -cond1;
		}
		cond2 = yb2 + yb1 - ya2 - ya1;
		if (cond2 < 0)
		{
			cond2 = -cond2;
		}
		condd1 = cond1 <= (xa2 - xa1 + xb2 - xb1);
		condd2 = cond2 <= (ya2 - ya1 + yb2 - yb1);

		result = condd1 && condd2;
		if (result == 1)
			break;
	}
	return result;
}

int saveBmp(const char *filename, unsigned char *imgBuf, int width, int height, int biBitCount)
{
	int i;
	int lineByte;
	FILE *pFile;
	BITMAPFILEHEADER  pBmpFileHeader;
	BITMAPINFOHEADER bmpInfo;
	RGBQUAD pColorTable[256];
	int colorTablesize;
	//unsigned short bfType;
	if (!imgBuf)
		return -1;

	colorTablesize = 0;
	if (biBitCount == 8)
		colorTablesize = 1024;

	for (i = 0; i < 256; i++)
	{
		pColorTable[i].rgbBlue = i;
		pColorTable[i].rgbGreen = i;
		pColorTable[i].rgbRed = i;
		pColorTable[i].rgbReserved = i;
	}

	lineByte = (width * biBitCount / 8 + 3) / 4 * 4;

	pFile = fopen((char *)filename, "wb");
	if (pFile == 0)
		return -1;

	pBmpFileHeader.bfType = 0x4D42;
	//(void)fwrite(&bfType, 1, sizeof(unsigned short), pFile);

	pBmpFileHeader.bfSize = sizeof(BITMAPFILEHEADER)+sizeof(BITMAPINFOHEADER)+colorTablesize + lineByte*height - 2;

	pBmpFileHeader.bfReserved1 = 0;

	pBmpFileHeader.bfReserved2 = 0;


	pBmpFileHeader.bfOffBits = 54 + colorTablesize;

	(void)fwrite(&(pBmpFileHeader.bfType), 1, sizeof(WORD), pFile);
	(void)fwrite(&(pBmpFileHeader.bfSize), 1, sizeof(DWORD), pFile);
	(void)fwrite(&(pBmpFileHeader.bfReserved1), 1, sizeof(WORD), pFile);
	(void)fwrite(&(pBmpFileHeader.bfReserved2), 1, sizeof(WORD), pFile);
	(void)fwrite(&(pBmpFileHeader.bfOffBits), 1, sizeof(DWORD), pFile);
	//printf("ok0\n");


	bmpInfo.biBitCount = biBitCount;

	bmpInfo.biClrImportant = 0;

	bmpInfo.biClrUsed = 0;

	bmpInfo.biCompression = 0;

	bmpInfo.biHeight = height;

	bmpInfo.biPlanes = 1;

	bmpInfo.biSize = 40;

	bmpInfo.biSizeImage = lineByte*height;

	bmpInfo.biWidth = width;

	bmpInfo.biXPelsPerMeter = 0;

	bmpInfo.biYPelsPerMeter = 0;


	(void)fwrite(&bmpInfo, 1, sizeof(BITMAPINFOHEADER), pFile);
	//printf("inforhead %d\n", sizeof(OSD_BITMAPINFOHEADER));


	if (biBitCount == 8)
	{
		(void)fwrite(pColorTable, 1, sizeof(RGBQUAD)* 256, pFile);
	}


	(void)fwrite(imgBuf, height*lineByte, 1, pFile);
	//printf("ok3\n");


	fclose(pFile);

	return 0;

}

static unsigned char *load_model(const char *filename, int *model_size)
{
	FILE *fp = fopen(filename, "rb");
	if (fp == NULL) {
		printf("fopen %s fail!\n", filename);
		return NULL;
	}
	fseek(fp, 0, SEEK_END);
	int model_len = ftell(fp);
	unsigned char *model = (unsigned char*)malloc(model_len);
	fseek(fp, 0, SEEK_SET);
	if (model_len != fread(model, 1, model_len, fp)) {
		printf("fread %s fail!\n", filename);
		free(model);
		return NULL;
	}
	*model_size = model_len;
	if (fp) {
		fclose(fp);
	}
	return model;
}

static void printRKNNTensor(rknn_tensor_attr *attr) {
	printf("index=%d name=%s n_dims=%d dims=[%d %d %d %d] n_elems=%d size=%d fmt=%d type=%d qnt_type=%d fl=%d zp=%d scale=%f\n",
		attr->index, attr->name, attr->n_dims, attr->dims[3], attr->dims[2], attr->dims[1], attr->dims[0],
		attr->n_elems, attr->size, 0, attr->type, attr->qnt_type, attr->fl, attr->zp, attr->scale);
}

//need to modify
//1 load model
//2 inception
//3 show result
static void *ImgProcess()
{
	BlobInfo fireBlobOut = { 0 };
	char cSocketBuffer[20];
	char chSend[20];
	int nFrameCount = 0;
	int nFireflag = 0;
	int xmin, ymin;
	int width, height;
	int i;
	bool bState = true;
	int err;
	rknn_context ctx;
	int ret;
	int model_len = 0;
	unsigned char *model;
	rga_buffer_t primg0, primg1, primg2;
	rga_arg_t *rga_arg = &g_rga;
	IM_STATUS STATUS;

	//char filename[20];

	sleep(5);

	gs_fd = UART_Open(gs_fd, "/dev/ttyS2"); //打开232口，返回文件描述符

	do{
		err = UART_Init(gs_fd, 2400, 0, 8, 1, 'N');   //设置232通讯参数 
		printf("Set 232 Port Exactly!\n");
	} while (FALSE == gs_fd && FALSE == err);

	// Load RKNN Model
	printf("Loading model ...\n");
	model = load_model("shield.rknn", &model_len);
	ret = rknn_init(&ctx, model, model_len, 0);
	if (ret < 0) {
		printf("rknn_init fail! ret=%d\n", ret);
		return NULL;
	}

	// Get Model Input Output Info
	rknn_input_output_num io_num;
	ret = rknn_query(ctx, RKNN_QUERY_IN_OUT_NUM, &io_num, sizeof(io_num));
	if (ret != RKNN_SUCC) {
		printf("rknn_query fail! ret=%d\n", ret);
		return NULL;
	}
	printf("model input num: %d, output num: %d\n", io_num.n_input, io_num.n_output);

	printf("input tensors:\n");
	rknn_tensor_attr input_attrs[io_num.n_input];
	memset(input_attrs, 0, sizeof(input_attrs));
	for (int i = 0; i < io_num.n_input; i++) {
		input_attrs[i].index = i;
		ret = rknn_query(ctx, RKNN_QUERY_INPUT_ATTR, &(input_attrs[i]), sizeof(rknn_tensor_attr));
		if (ret != RKNN_SUCC) {
			printf("rknn_query fail! ret=%d\n", ret);
			return NULL;
		}
		printRKNNTensor(&(input_attrs[i]));
	}

	printf("output tensors:\n");
	rknn_tensor_attr output_attrs[io_num.n_output];
	memset(output_attrs, 0, sizeof(output_attrs));
	for (int i = 0; i < io_num.n_output; i++) {
		output_attrs[i].index = i;
		ret = rknn_query(ctx, RKNN_QUERY_OUTPUT_ATTR, &(output_attrs[i]), sizeof(rknn_tensor_attr));
		if (ret != RKNN_SUCC) {
			printf("rknn_query fail! ret=%d\n", ret);
			return NULL;
		}
		printRKNNTensor(&(output_attrs[i]));
	}
	// Set Input Data
	rknn_input inputs[1];
	// Get Output
	rknn_output outputs[1];
	detect_result_group_t detect_result_group;

	while (!quit) {
		if (!g_bCanCopy)
		{
            fireBlobOut.width = 0;
			fireBlobOut.height = 0;
		   	//nFireflag = FireDetect(0, IMGWID, IMGHEI, gs_nFireGrade, &disBlob, &fireBlobOut, min_area, max_area);
			/*inception*/
			if (proc_mb != NULL)
			{
				/*1 preparedata*/
				primg0 = wrapbuffer_fd(RK_MPI_MB_GetFD(proc_mb), rga_arg->u32SrcWidth, rga_arg->u32SrcHeight, RK_FORMAT_YCrCb_420_SP);
				primg1 = wrapbuffer_fd(RK_MPI_MB_GetFD(cv_mb), IMGWID, IMGHEI, RK_FORMAT_RGB_888);
				primg2 = wrapbuffer_fd(RK_MPI_MB_GetFD(rs_mb), AIWID, AIHEI, RK_FORMAT_RGB_888);
				STATUS = imcvtcolor(primg0, primg1, RK_FORMAT_YCrCb_420_SP, RK_FORMAT_RGB_888);
				if (STATUS != IM_STATUS_SUCCESS)
					printf(">>>>>>>>>>>>>>>>imcvtcolor failed: %s\n", imStrError(STATUS));
				STATUS = imresize(primg1, primg2);
				if (STATUS != IM_STATUS_SUCCESS)
					printf(">>>>>>>>>>>>>>>>imresize failed: %s\n", imStrError(STATUS));
				/*if ((nFrameCount % 10) == 0)
				{
					sprintf(filename, "test%d.bmp", nFrameCount /  10);
					saveBmp(filename, (unsigned char *)RK_MPI_MB_GetPtr(rs_mb), AIWID, AIHEI, 24);
				}*/
				/*2 set input*/
				memset(inputs, 0, sizeof(inputs));
				inputs[0].index = 0;
				inputs[0].type = RKNN_TENSOR_UINT8;
				inputs[0].size = AIWID*AIHEI*3;
				inputs[0].fmt = RKNN_TENSOR_NHWC;
				inputs[0].buf = RK_MPI_MB_GetPtr(rs_mb);

				ret = rknn_inputs_set(ctx, io_num.n_input, inputs);
				if (ret < 0) {
					printf("rknn_input_set fail! ret=%d\n", ret);
					return 0;
				}

				// Run
				//printf("rknn_run\n");
				ret = rknn_run(ctx, NULL);
				if (ret < 0) {
					printf("rknn_run fail! ret=%d\n", ret);
					return 0;
				}
				printf("rknn_run\n");
				memset(outputs, 0, sizeof(outputs));
				outputs[0].want_float = 1;
				ret = rknn_outputs_get(ctx, io_num.n_output, outputs, NULL);
				if (ret < 0) {
					printf("rknn_outputs_get fail! ret=%d\n", ret);
					return 0;
				}

				// Post Process
				/*int xmin = AIWID, ymin = AIHEI, xmax = 0, ymax = 0, nCount = 0;
				int nOffset, nfirst=0;
				float *pBuf = outputs[0].buf;
				float fThr = 0.2;
				//if (nfirst = 0)
				{
					if (nfirst % 100 == 0)
					{
						nOffset = AIWID*AIHEI;
						for (int i = 0; i < nOffset; i += 10)
						{
							printf("%f %f %f %f %f %f %f %f %f %f\n", pBuf[i], pBuf[i+1],
								pBuf[i + 2], pBuf[i + 3], pBuf[i + 4], pBuf[i + 5], pBuf[i + 6], pBuf[i + 7], pBuf[i + 8], pBuf[i + 9] );
						}
						nfirst = 0;
					}
					nfirst++;
				}
				for (int j = 0; j < AIHEI; j++)
				{
					nOffset = j*AIWID;
					for (int i = 0; i < AIWID; i++)
					{
						if (pBuf[nOffset + i] < fThr)
						{
							if (i < xmin)
								xmin = i;
							else if (i > xmax)
								xmax = i;
							if (j < ymin)
								ymin = j;
							else if (j > ymax)
								ymax = j;
							nCount++;
						}
					}
					printf("the number of smoke points = %d\n", nCount);
					printf("the area is = (%d %d %d %d)\n", xmin, ymin, xmax, ymax);
				}
				if (nCount > 32)
				{
					detect_result_group.count = 1;
					detect_result_group.results[0].box.left = xmin;
					detect_result_group.results[0].box.top = ymin;
					detect_result_group.results[0].box.right = xmax;
					detect_result_group.results[0].box.bottom = ymax;
				}
				else
					detect_result_group.count = 0;*/
				postProcessSSD((float *)(outputs[0].buf), (float *)(outputs[1].buf), AIWID, AIHEI, &detect_result_group);
				// Release rknn_outputs
				rknn_outputs_release(ctx, 1, outputs);

				// Draw Objects
				if(detect_result_group.count > 0) {
					detect_result_t *det_result = &(detect_result_group.results[0]);
					if (strcmp(det_result->name,"people") == 0)
					{
						det_result->box.left = det_result->box.left > 4 ? det_result->box.left : 4;
						det_result->box.left = det_result->box.left < (AIWID - 4) ? det_result->box.left : (AIWID - 4);
						det_result->box.right = det_result->box.right > 4 ? det_result->box.right : 4;
						det_result->box.right = det_result->box.right < (AIWID - 4) ? det_result->box.right : (AIWID - 4);
						det_result->box.top = det_result->box.top > 4 ? det_result->box.top : 4;
						det_result->box.top = det_result->box.top < (AIHEI - 4) ? det_result->box.top : (AIHEI - 4);
						det_result->box.bottom = det_result->box.bottom > 4 ? det_result->box.bottom : 4;
						det_result->box.bottom = det_result->box.bottom < (AIHEI - 4) ? det_result->box.bottom : (AIHEI - 4);
						fireBlobOut.xmin = det_result->box.left*IMGWID / AIWID;
						fireBlobOut.ymin = det_result->box.top*IMGHEI / AIHEI;
						fireBlobOut.width = (det_result->box.right - det_result->box.left)*IMGWID / AIWID;
						fireBlobOut.height = (det_result->box.bottom - det_result->box.top)*IMGHEI / AIHEI;
					}
				}
			}
			/*end*/
			g_rga.u32RgaX = fireBlobOut.xmin;
			g_rga.u32RgaY = fireBlobOut.ymin; //IMGHEI - fireBlobOut.ymin - fireBlobOut.height;
			g_rga.u32RgaWidth = fireBlobOut.width;
			g_rga.u32RgaHeight = fireBlobOut.height;
			if (nFireflag == 1)
			{
				if ((crossrect(fireBlobOut) == 0) && (gs_fire == false))
				{
					gs_fire = true;
				}
			}
			if (gs_fire == true && gs_nAutoReset == 1)
			{
				nAlarmTimeCount++;
				if (nAlarmTimeCount >= 1000)
				{
					nAlarmTimeCount = 1;
					//reset();
					//nFrameCount = 0;
					chSend[0] = 0xfc;
					chSend[1] = 0x31;
					chSend[2] = 0x43;  //reset
					chSend[3] = (chSend[0] ^ chSend[1]) ^ chSend[2];//255-(chSend[0]+chSend[1]+chSend[2])+1;//				
					chSend[4] = 0xfe;

					UART_Send(gs_fd, chSend, 5);  //send reset command
					gs_fire = false;
				}
			}
			if (gs_fire == true)
			{

				if ((nFrameCount % 10) == 0)
				{
					xmin = fireBlobOut.xmin + gs_nOffX;
					ymin = fireBlobOut.ymin + gs_nOffY;

					xmin = (xmin<2) ? 2 : xmin;
					xmin = (xmin>718) ? 718 : xmin;
					ymin = (ymin<2) ? 2 : ymin;
					ymin = (ymin>574) ? 574 : ymin;

					int width = fireBlobOut.width + 24;
					int height = fireBlobOut.height + 24;

					if (xmin + width>718)
					{
						width = 718 - xmin;
					}

					if (ymin + height>574)
					{
						height = 574 - ymin;
					}

					cSocketBuffer[0] = 221;
					cSocketBuffer[1] = 0x07;
					cSocketBuffer[2] = (fireBlobOut.xmin) & 0xff;
					cSocketBuffer[3] = (fireBlobOut.xmin & 0xff00) >> 8;
					cSocketBuffer[4] = fireBlobOut.ymin & 0xff;
					cSocketBuffer[5] = (fireBlobOut.ymin & 0xff00) >> 8;
					cSocketBuffer[6] = fireBlobOut.width & 0xff;
					cSocketBuffer[7] = (fireBlobOut.width & 0xff00) >> 8;
					cSocketBuffer[8] = fireBlobOut.height & 0xff;
					cSocketBuffer[9] = (fireBlobOut.height & 0xff00) >> 8;
					cSocketBuffer[10] = 255;
					//send to all client
					for (i = 0; i < MAXCLIENT; i++)
					{
						if (gs_nClientSocket[i] > -1)
						{
							write(gs_nClientSocket[i], cSocketBuffer, 11);
						}
					}
					chSend[0] = 0xfc;
					chSend[1] = 0x31;
					chSend[2] = 0x66;
					chSend[3] = cSocketBuffer[2];
					chSend[4] = cSocketBuffer[3];
					chSend[5] = cSocketBuffer[4];
					chSend[6] = cSocketBuffer[5];
					chSend[7] = cSocketBuffer[6];
					chSend[8] = cSocketBuffer[7];
					chSend[9] = cSocketBuffer[8];
					chSend[10] = cSocketBuffer[9];
					chSend[11] = 0;
					chSend[12] = 0xfe;
					for (i = 0; i < 11; i++)
						chSend[11] = (chSend[11] ^ chSend[i]);
					UART_Send(gs_fd, chSend, 13);
				}

			}
			if (gs_fire == false)
			{
				//nFrameCount++;
				if ((nFrameCount % 40) == 0)
				{
					//send to all client
					for (i = 0; i < MAXCLIENT; i++)
					{
						if (gs_nClientSocket[i] > -1)
						{
							cSocketBuffer[0] = 221;
							cSocketBuffer[1] = 0x05;
							cSocketBuffer[2] = 255;
							cSocketBuffer[3] = (char)gs_nFireGrade;
							cSocketBuffer[4] = (char)gs_nAutoReset;
							write(gs_nClientSocket[i], cSocketBuffer, 5);
						}
					}
					chSend[0] = 0xfc;
					chSend[1] = 0x31;
					chSend[2] = 0x31;
					chSend[3] = (chSend[0] ^ chSend[1]) ^ chSend[2]; //255-(chSend[0]+chSend[1]+chSend[2])+1;//				
					chSend[4] = 0xfe;
					UART_Send(gs_fd, chSend, 5);
					//printf("heart signal\n");
				}
			}
			g_bCanCopy = true;
			nFrameCount++;
		}
	}
	return 0;
}

static void *GetMediaBuffer() 
{
  int frame_id = 0;
  //char filename[20];
  MEDIA_BUFFER mb = NULL;
  rga_arg_t *rga_arg = &g_rga;
  MEDIA_BUFFER pat_mb = NULL;
  IM_STATUS STATUS;
  rga_buffer_t pat;
  rga_buffer_t src;
  rga_buffer_t dest;
  int ret;
  MB_IMAGE_INFO_S stImageInfo = {
            IMGWID, IMGHEI, IMGWID,IMGHEI, IMAGE_TYPE_ARGB8888};
  printf("in GetMediaBuffer\n");
  while (!quit) {
    mb = RK_MPI_SYS_GetMediaBuffer(RK_ID_VI, 0, -1);
    if (!mb) {
      printf("RK_MPI_SYS_GetMediaBuffer get null buffer!\n");
      break;
    }
    //printf("get a frame\n");
    pat_mb = RK_MPI_MB_CreateImageBuffer(&stImageInfo, RK_TRUE, 0);
    if (!pat_mb) {
        printf("ERROR: RK_MPI_MB_CreateImageBuffer get null buffer!\n");
    }

    /*if ((frame_id % 10) == 0) 
     {
        //fwrite(RK_MPI_MB_GetPtr(mb), 1, RK_MPI_MB_GetSize(mb), save_file);
	    //sprintf(filename, "test%d.bmp", frame_id%6);
	    //saveBmp(filename, (unsigned char *)RK_MPI_MB_GetPtr(mb), IMGWID, IMGHEI, 8);
        //printf("#Save frame-%d to bmpfile\n", frame_id);
        
         rga_arg->u32RgaWidth += 5;
         rga_arg->u32RgaHeight += 5;
         if(rga_arg->u32RgaWidth > 300)
             rga_arg->u32RgaWidth = 300;
         if(rga_arg->u32RgaHeight > 300)
             rga_arg->u32RgaHeight = 300;
      }*/
	if (frame_id > 80)
	{
		if (g_bCanCopy)
		{
			src = wrapbuffer_fd(RK_MPI_MB_GetFD(mb), rga_arg->u32SrcWidth, rga_arg->u32SrcHeight, RK_FORMAT_YCrCb_420_SP);
			dest = wrapbuffer_fd(RK_MPI_MB_GetFD(proc_mb), rga_arg->u32SrcWidth, rga_arg->u32SrcHeight, RK_FORMAT_YCrCb_420_SP);
			imcopy(src, dest);
			g_bCanCopy = false;
		}


		if (pat_mb != NULL)
		{
			if ((rga_arg->u32RgaWidth) > 0 && (rga_arg->u32RgaHeight > 0)) //draw fire rect
			{
				src = wrapbuffer_fd(RK_MPI_MB_GetFD(mb), rga_arg->u32SrcWidth, rga_arg->u32SrcHeight, RK_FORMAT_YCrCb_420_SP);
				pat = wrapbuffer_fd(RK_MPI_MB_GetFD(pat_mb), rga_arg->u32SrcWidth, rga_arg->u32SrcHeight, RK_FORMAT_RGBA_8888);
				RGA_Clear_Rect(pat, rga_arg->u32SrcWidth, rga_arg->u32SrcHeight);
				STATUS = RGA_Rect_draw2(pat, rga_arg->u32RgaX, rga_arg->u32RgaY, rga_arg->u32RgaWidth, rga_arg->u32RgaHeight, 4);
				if (STATUS != IM_STATUS_SUCCESS)
					printf(">>>>>>>>>>>>>>>>RGA_Rect_draw failed: %s\n", imStrError(STATUS));
				imcomposite(src, pat, src, IM_ALPHA_BLEND_DST_OVER);
                                //printf("%d %d %d %d\n", rga_arg->u32RgaX, rga_arg->u32RgaY, rga_arg->u32RgaWidth, rga_arg->u32RgaHeight);
			}
		}
	}
    frame_id++;
	
     // send from VI to VENC
	 ret = RK_MPI_SYS_SendMediaBuffer(RK_ID_VENC, 0, mb);
	 if(ret !=0) {
		 printf("RK_MPI_SYS_SendMediaBuffer faled:%d\n",ret);
	 }

     RK_MPI_MB_ReleaseBuffer(mb);
     if(pat_mb != NULL)
     {
    	RK_MPI_MB_ReleaseBuffer(pat_mb);
     }

   }

   return NULL;
}



static void *GetMediaBuffer2()
{
	MEDIA_BUFFER mb;
	while (!quit) {
		
      // send video buffer
      mb = RK_MPI_SYS_GetMediaBuffer(RK_ID_VENC,0, -1);
	  if (!mb) {
		  printf("RK_MPI_SYS_GetMediaBuffer get null buffer!\n");
		  break;
	  }
	
	  if (g_rtsplive && g_rtsp_session) {
		rtsp_tx_video(g_rtsp_session, RK_MPI_MB_GetPtr(mb), RK_MPI_MB_GetSize(mb),
					  RK_MPI_MB_GetTimestamp(mb));
		rtsp_do_event(g_rtsplive);
	  }
		
        RK_MPI_MB_ReleaseBuffer(mb);		
		
	}
	return 0;
}	

void video_packet_cb(MEDIA_BUFFER mb) {
  static RK_S32 packet_cnt = 0;
  if (quit)
    return;

  printf("#Get packet-%d, size %zu\n", packet_cnt, RK_MPI_MB_GetSize(mb));

  if (g_rtsplive && g_rtsp_session) {
    rtsp_tx_video(g_rtsp_session, RK_MPI_MB_GetPtr(mb), RK_MPI_MB_GetSize(mb),
                  RK_MPI_MB_GetTimestamp(mb));
    rtsp_do_event(g_rtsplive);
  }

  RK_MPI_MB_ReleaseBuffer(mb);
  packet_cnt++;
}

static RK_CHAR optstr[] = "?::a::w:h:c:e:d:I:M:";
static const struct option long_options[] = {
    {"aiq", optional_argument, NULL, 'a'},
    {"device_name", required_argument, NULL, 'd'},
    {"width", required_argument, NULL, 'w'},
    {"height", required_argument, NULL, 'h'},
    {"frame_cnt", required_argument, NULL, 'c'},
    {"encode", required_argument, NULL, 'e'},
    {"camid", required_argument, NULL, 'I'},
    {"multictx", required_argument, NULL, 'M'},
    {"help", optional_argument, NULL, '?'},
    {NULL, 0, NULL, 0},
};

static void print_usage(const RK_CHAR *name) {
  printf("usage example:\n");
#ifdef RKAIQ
  printf("\t%s [-a [iqfiles_dir]] [-w 1920] "
         "[-h 1080]"
         "[-d rkispp_scale0] "
         "[-e 0] "
         "[-I 0] "
         "[-M 0] "
         "\n",
         name);
  printf("\t-a | --aiq: enable aiq with dirpath provided, eg:-a "
         "/oem/etc/iqfiles/, "
         "set dirpath emtpty to using path by default, without this option aiq "
         "should run in other application\n");
  printf("\t-M | --multictx: switch of multictx in isp, set 0 to disable, set "
         "1 to enable. Default: 0\n");
#else
  printf("\t%s [-w 1920] "
         "[-h 1080]"
         "[-I 0] "
         "[-d rkispp_scale0] "
         "[-e 0] "
         "\n",
         name);
#endif
  printf("\t-I | --camid: camera ctx id, Default 0\n");
  printf("\t-w | --width: VI width, Default:1920\n");
  printf("\t-h | --heght: VI height, Default:1080\n");
  printf("\t-d | --device_name set pcDeviceName, Default:rkispp_scale0, "
         "Option:[rkispp_scale0, rkispp_scale1, rkispp_scale2]\n");
  printf("\t-e | --encode: encode type, Default:h264, Value:h264, h265\n");
}

int InitSocket()
{
	int err, i;							
	struct sockaddr_in server_addr;	

	gs_nSocket = socket(AF_INET, SOCK_STREAM, 0);
	if (gs_nSocket < 0){							
		printf("socket error\n");
		return 0;
	}

	for (i = 0; i < MAXCLIENT; i++)
		gs_nClientSocket[i] = -1;

	bzero(&server_addr, sizeof(server_addr));			
	server_addr.sin_family = AF_INET;					
	server_addr.sin_addr.s_addr = htonl(INADDR_ANY);	
	server_addr.sin_port = htons(SERVERPORT);				

	err = bind(gs_nSocket, (struct sockaddr*)&server_addr, sizeof(server_addr));
	if (err < 0){
		printf("bind error\n");
		return -1;
	}

	err = listen(gs_nSocket, 2);   
	if (err < 0){										
		printf("listen error\n");
		return 0;
	}

	return 1;
}


void InitGPIO()
{
	//set GPIO work mode
	//GPIO2_D6
	system("echo 94 > /sys/class/gpio/export");
	system("echo out > /sys/class/gpio/gpio94/direction");
	//GPIO2_D7
	system("echo 95 > /sys/class/gpio/export");
	system("echo out > /sys/class/gpio/gpio95/direction");
	//GPIO3_A0
	system("echo 96 > /sys/class/gpio/export");
	system("echo out > /sys/class/gpio/gpio96/direction");
	//GPIO2_D1
	system("echo 89 > /sys/class/gpio/export");
	system("echo out > /sys/class/gpio/gpio89/direction");
	//GPIO1_B3
	system("echo 43 > /sys/class/gpio/export");
	system("echo out > /sys/class/gpio/gpio43/direction");
	//GPIO1_B4
	system("echo 44 > /sys/class/gpio/export");
	system("echo out > /sys/class/gpio/gpio44/direction");
	//GPIO1_C0
	system("echo 48 > /sys/class/gpio/export");
	system("echo out > /sys/class/gpio/gpio48/direction");
	//GPIO1_C1
	system("echo 49 > /sys/class/gpio/export");
	system("echo out > /sys/class/gpio/gpio49/direction");
}

void handle_signal(int s)
{
	printf("<--------------------------------------------------->\n");
	printf("recv signal %d", s);
	printf("<--------------------------------------------------->\n");
	sleep(1);
	if (gs_fd != FALSE)
	{
		UART_Close(gs_fd);
		gs_fd = 0;
	}
	if (gs_nSocket > 0)
	{
		close(gs_nSocket);
	}
	fclose(stderr);
	exit(-1);
}

void initFire(int nWid, int nHei)
{
	MB_IMAGE_INFO_S stImageInfo0 = { IMGWID, IMGHEI, IMGWID, IMGHEI, IMAGE_TYPE_NV12 };
	MB_IMAGE_INFO_S stImageInfo1 = { IMGWID, IMGHEI, IMGWID, IMGHEI, IMAGE_TYPE_RGB888 };
	MB_IMAGE_INFO_S stImageInfo2 = { AIWID, AIHEI, AIWID, AIHEI, IMAGE_TYPE_RGB888 };
	proc_mb = RK_MPI_MB_CreateImageBuffer(&stImageInfo0, RK_TRUE, 0);
	if (!proc_mb) {
		printf("ERROR: create process buffer failed!\n");
	}
	cv_mb = RK_MPI_MB_CreateImageBuffer(&stImageInfo1, RK_TRUE, 0);
	if (!cv_mb) {
		printf("ERROR: create cv buffer failed!\n");
	}
	rs_mb = RK_MPI_MB_CreateImageBuffer(&stImageInfo2, RK_TRUE, 0);
	if (!rs_mb) {
		printf("ERROR: create rs buffer failed!\n");
	}
}

void releaseFire()
{
	if (proc_mb != NULL)
		RK_MPI_MB_ReleaseBuffer(proc_mb);
	if (cv_mb != NULL)
		RK_MPI_MB_ReleaseBuffer(cv_mb);
	if (rs_mb != NULL)
		RK_MPI_MB_ReleaseBuffer(rs_mb);
}

void InitSignal(void)
{
	signal(SIGINT, SIG_IGN);
	signal(SIGPIPE, SIG_IGN);
	signal(SIGFPE, handle_signal);
	signal(SIGHUP, handle_signal);
	signal(SIGILL, handle_signal);
	signal(SIGIOT, handle_signal);
	signal(SIGQUIT, handle_signal);
	signal(SIGTERM, handle_signal);
	signal(SIGSEGV, handle_signal);
}

int main(int argc, char *argv[]) {
  RK_U32 u32Width = IMGWID;
  RK_U32 u32Height = IMGHEI;
  RK_CHAR *pDeviceName = "rkispp_scale0";
  RK_CHAR *pIqfilesPath = NULL;
  CODEC_TYPE_E enCodecType = RK_CODEC_TYPE_H264;
  RK_CHAR *pCodecName = "H264";
  RK_S32 s32CamId = 0;
  int bSocketInit = 0;
#ifdef RKAIQ
  RK_BOOL bMultictx = RK_FALSE;
#endif
  int c;
  int ret = 0;
  while ((c = getopt_long(argc, argv, optstr, long_options, NULL)) != -1) {
    const char *tmp_optarg = optarg;
    switch (c) {
    case 'a':
      if (!optarg && NULL != argv[optind] && '-' != argv[optind][0]) {
        tmp_optarg = argv[optind++];
      }
      if (tmp_optarg) {
        pIqfilesPath = (char *)tmp_optarg;
      } else {
        pIqfilesPath = "/oem/etc/iqfiles";
      }
      break;
    case 'w':
      u32Width = atoi(optarg);
      break;
    case 'h':
      u32Height = atoi(optarg);
      break;
    case 'd':
      pDeviceName = optarg;
      break;
    case 'e':
      if (!strcmp(optarg, "h264")) {
        enCodecType = RK_CODEC_TYPE_H264;
        pCodecName = "H264";
      } else if (!strcmp(optarg, "h265")) {
        enCodecType = RK_CODEC_TYPE_H265;
        pCodecName = "H265";
      } else {
        printf("ERROR: Invalid encoder type.\n");
        return 0;
      }
      break;
    case 'I':
      s32CamId = atoi(optarg);
      break;
#ifdef RKAIQ
    case 'M':
      if (atoi(optarg)) {
        bMultictx = RK_TRUE;
      }
      break;
#endif
    case '?':
    default:
      print_usage(argv[0]);
      return 0;
    }
  }

  printf("#Device: %s\n", pDeviceName);
  printf("#CodecName:%s\n", pCodecName);
  printf("#Resolution: %dx%d\n", u32Width, u32Height);
  printf("#CameraIdx: %d\n\n", s32CamId);
#ifdef RKAIQ
  printf("#bMultictx: %d\n\n", bMultictx);
  printf("#Aiq xml dirpath: %s\n\n", pIqfilesPath);
#endif
pIqfilesPath = "/oem/etc/iqfiles";
printf("pIqfilesPath=%s\n",pIqfilesPath);
  if (pIqfilesPath) {
#ifdef RKAIQ
    printf("..........rk_aiq_working_mode_t\n");
    rk_aiq_working_mode_t hdr_mode = RK_AIQ_WORKING_MODE_NORMAL;
    int fps = 30;
    SAMPLE_COMM_ISP_Init(s32CamId, hdr_mode, bMultictx, pIqfilesPath);
    SAMPLE_COMM_ISP_Run(s32CamId);
    SAMPLE_COMM_ISP_SetFrameRate(s32CamId, fps);
#endif
  }


  InitSignal();
  //InitGPIO();
  ReadINI();
  bSocketInit = InitSocket();
  initFire(IMGWID, IMGHEI);
  // init rtsp
  g_rtsplive = create_rtsp_demo(554);
  g_rtsp_session = rtsp_new_session(g_rtsplive, "/live/main_stream");
  if (enCodecType == RK_CODEC_TYPE_H264) {
    rtsp_set_video(g_rtsp_session, RTSP_CODEC_ID_VIDEO_H264, NULL, 0);
  } else if (enCodecType == RK_CODEC_TYPE_H265) {
    rtsp_set_video(g_rtsp_session, RTSP_CODEC_ID_VIDEO_H265, NULL, 0);
  } else {
    printf("not support other type\n");
    return -1;
  }
  rtsp_sync_video_ts(g_rtsp_session, rtsp_get_reltime(), rtsp_get_ntptime());

  RK_MPI_SYS_Init();
  VI_CHN_ATTR_S vi_chn_attr;
  vi_chn_attr.pcVideoNode = pDeviceName;
  vi_chn_attr.u32BufCnt = 3;
  vi_chn_attr.u32Width = u32Width;
  vi_chn_attr.u32Height = u32Height;
  vi_chn_attr.enPixFmt = IMAGE_TYPE_NV12;
  vi_chn_attr.enBufType = VI_CHN_BUF_TYPE_MMAP;
  vi_chn_attr.enWorkMode = VI_WORK_MODE_NORMAL;
  ret = RK_MPI_VI_SetChnAttr(s32CamId, 0, &vi_chn_attr);
  ret |= RK_MPI_VI_EnableChn(s32CamId, 0);
  if (ret) {
    printf("ERROR: create VI[0] error! ret=%d\n", ret);
    return 0;
  }

  VENC_CHN_ATTR_S venc_chn_attr;
  memset(&venc_chn_attr, 0, sizeof(venc_chn_attr));
  switch (enCodecType) {
  case RK_CODEC_TYPE_H265:
    venc_chn_attr.stVencAttr.enType = RK_CODEC_TYPE_H265;
    venc_chn_attr.stRcAttr.enRcMode = VENC_RC_MODE_H265CBR;
    venc_chn_attr.stRcAttr.stH265Cbr.u32Gop = 30;
    venc_chn_attr.stRcAttr.stH265Cbr.u32BitRate = u32Width * u32Height;
    // frame rate: in 30/1, out 30/1.
    venc_chn_attr.stRcAttr.stH265Cbr.fr32DstFrameRateDen = 1;
    venc_chn_attr.stRcAttr.stH265Cbr.fr32DstFrameRateNum = 30;
    venc_chn_attr.stRcAttr.stH265Cbr.u32SrcFrameRateDen = 1;
    venc_chn_attr.stRcAttr.stH265Cbr.u32SrcFrameRateNum = 30;
    break;
  case RK_CODEC_TYPE_H264:
  default:
    venc_chn_attr.stVencAttr.enType = RK_CODEC_TYPE_H264;
    venc_chn_attr.stRcAttr.enRcMode = VENC_RC_MODE_H264CBR;
    venc_chn_attr.stRcAttr.stH264Cbr.u32Gop = 30;
    venc_chn_attr.stRcAttr.stH264Cbr.u32BitRate = u32Width * u32Height;
    // frame rate: in 30/1, out 30/1.
    venc_chn_attr.stRcAttr.stH264Cbr.fr32DstFrameRateDen = 1;
    venc_chn_attr.stRcAttr.stH264Cbr.fr32DstFrameRateNum = 30;
    venc_chn_attr.stRcAttr.stH264Cbr.u32SrcFrameRateDen = 1;
    venc_chn_attr.stRcAttr.stH264Cbr.u32SrcFrameRateNum = 30;
    break;
  }
  venc_chn_attr.stVencAttr.imageType = IMAGE_TYPE_NV12;
  venc_chn_attr.stVencAttr.u32PicWidth = u32Width;
  venc_chn_attr.stVencAttr.u32PicHeight = u32Height;
  venc_chn_attr.stVencAttr.u32VirWidth = u32Width;
  venc_chn_attr.stVencAttr.u32VirHeight = u32Height;
  venc_chn_attr.stVencAttr.u32Profile = 77;
  ret = RK_MPI_VENC_CreateChn(0, &venc_chn_attr);
  if (ret) {
    printf("ERROR: create VENC[0] error! ret=%d\n", ret);
    return 0;
  }
#if 0
  MPP_CHN_S stEncChn;
  stEncChn.enModId = RK_ID_VENC;
  stEncChn.s32DevId = 0;
  stEncChn.s32ChnId = 0;
  ret = RK_MPI_SYS_RegisterOutCb(&stEncChn, video_packet_cb);
  if (ret) {
    printf("ERROR: register output callback for VENC[0] error! ret=%d\n", ret);
    return 0;
  }

  MPP_CHN_S stSrcChn;
  stSrcChn.enModId = RK_ID_VI;
  stSrcChn.s32DevId = 0;
  stSrcChn.s32ChnId = 0;
  MPP_CHN_S stDestChn;
  stDestChn.enModId = RK_ID_VENC;
  stDestChn.s32DevId = 0;
  stDestChn.s32ChnId = 0;
  ret = RK_MPI_SYS_Bind(&stSrcChn, &stDestChn);
  if (ret) {
    printf("ERROR: Bind VI[0] and VENC[0] error! ret=%d\n", ret);
    return 0;
  }
#endif
  //SAMPLE_COMM_ISP_SET_ManualExposureManualGain(s32CamId, g_uShutter, g_uGain); //set shutter and gain
  memset(&g_rga, 0, sizeof(g_rga));
  g_rga.u32SrcWidth = IMGWID;
  g_rga.u32SrcHeight = IMGHEI;
  g_rga.u32RgaX = 100;
  g_rga.u32RgaY = 100;
  g_rga.u32RgaWidth = 0;
  g_rga.u32RgaHeight = 0;

  printf("%s initial finish\n", __func__);
  signal(SIGINT, sigterm_handler);

  ret = RK_MPI_VI_StartStream(s32CamId, 0);
  if (ret) {
	  printf("Start VI[0] failed! ret=%d\n", ret);
	  return -1;
  }

  pthread_t read_thread;
  pthread_create(&read_thread, NULL, GetMediaBuffer, NULL);
  
  pthread_t venc_thread;
  pthread_create(&venc_thread, NULL, GetMediaBuffer2, NULL);

  pthread_t proc_thread;
  pthread_create(&proc_thread, NULL, ImgProcess, NULL);

  if (bSocketInit == 1)
  {
	  pthread_t socket_thread;
	  pthread_create(&socket_thread, NULL, SocketConnectProc, NULL);
  }

  while (!quit) {
    usleep(500000);
  }

  printf("%s exit!\n", __func__);
  if (g_rtsplive)
    rtsp_del_demo(g_rtsplive);
  releaseFire();
#if 0
  // unbind first
  ret = RK_MPI_SYS_UnBind(&stSrcChn, &stDestChn);
  if (ret) {
    printf("ERROR: UnBind VI[0] and VENC[0] error! ret=%d\n", ret);
    return 0;
  }
 #endif
  // destroy venc before vi
  ret = RK_MPI_VENC_DestroyChn(0);
  if (ret) {
    printf("ERROR: Destroy VENC[0] error! ret=%d\n", ret);
    return 0;
  }
  // destroy vi
  ret = RK_MPI_VI_DisableChn(s32CamId, 0);
  if (ret) {
    printf("ERROR: Destroy VI[0] error! ret=%d\n", ret);
    return 0;
  }

  if (pIqfilesPath) {
#ifdef RKAIQ
    SAMPLE_COMM_ISP_Stop(s32CamId);
#endif
  }
  return 0;
}
