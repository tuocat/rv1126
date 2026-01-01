#ifndef _FIREDETECT_H_
#define _FIREDETECT_H_

typedef unsigned long       DWORD;
typedef unsigned char       BYTE;
typedef unsigned short      WORD;
typedef long LONG;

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

typedef struct STATUS {
	int fireflag;
	int stopflag;

}Status;


int SharpAngleStat(unsigned char *pIn, BlobInfo m_TargetRect,unsigned int lWidth,unsigned int lHeight,unsigned int *positionX,unsigned int *positionY);

//void RegionGrow83(int nSeedX,int nSeedY,const unsigned char* pImage,unsigned char* pImageLabel,short b,short nWidth, short nHeight,BlobInfo *rct);

int imgRegionGrow( unsigned char *in_data, unsigned char *out_data, BlobInfo InRect,BlobInfo *CoordRct,int cols, int rows,int minarea,int*pnGrowQueX, int*pnGrowQueY);

int crossRect( BlobInfo src1, BlobInfo src2,BlobInfo dst);

void initFire(int nWid, int nHei);

void reset();

void releaseFire();

void CopyRawImage(unsigned char* pRaw, int nChan, int nSize);

int FireDetect(int mChNum, int nWid, int nHei,int mGrade,BlobInfo* disBlob,BlobInfo* pBlobOut,int min_area,int max_area);

int Search_Fire(int nChannel,int nWidth, int nHeight,BlobInfo SearchBlob,BlobInfo *pBlobOut,int direction );

int Search_Fire_Whole(int nChannel,int nWidth, int nHeight,BlobInfo *pBlobOut,int nCountframe,int grade);
int Search(int nChannel,int nWidth, int nHeight );

#endif
