/* Host-only optimal parser for the radio's existing bounded LZSS format.
 * Output format is unchanged: one flag byte per eight tokens; 12-bit ring,
 * lengths 3..18. All matches refer to previously emitted input bytes.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do {if(!(x)){fprintf(stderr,"LZSS: %s\n",#x);return 1;}}while(0)
int main(int argc,char **argv) {
    CHECK(argc==3);FILE *f=fopen(argv[1],"rb");CHECK(f);
    CHECK(!fseek(f,0,SEEK_END));long z=ftell(f);CHECK(z>0&&z<=10*1024*1024);rewind(f);
    size_t n=(size_t)z;uint8_t *in=malloc(n),*best=calloc(n,1);
    uint16_t *distance=calloc(n,sizeof(*distance));
    int32_t *prev=malloc(n*sizeof(*prev)),*head=malloc(65536*sizeof(*head));
    uint32_t (*cost)[8]=calloc(n+19,sizeof(*cost));
    uint8_t (*take)[8]=malloc(n*sizeof(*take));
    CHECK(in&&best&&distance&&prev&&head&&cost&&take);
    CHECK(fread(in,1,n,f)==n);fclose(f);memset(head,255,65536*sizeof(*head));
    for(size_t p=0;p<n;p++) {
        if(p+3>n){prev[p]=-1;continue;}
        unsigned h=((unsigned)in[p]*251u+(unsigned)in[p+1]*31u+in[p+2])&65535;
        int32_t q=head[h];prev[p]=q;head[h]=(int32_t)p;
        unsigned limit=n-p<18?n-p:18,max=2;
        for(;q>=0&&p-(size_t)q<=4096;q=prev[q]) {
            if(in[q]!=in[p]||in[q+1]!=in[p+1]||in[q+2]!=in[p+2])continue;
            unsigned k=3;while(k<limit&&in[q+k]==in[p+k])k++;
            if(k>max){max=k;distance[p]=(uint16_t)(p-(size_t)q);if(k==limit)break;}
        }
        if(max>=3)best[p]=(uint8_t)max;
    }
    for(size_t p=n;p-->0;)for(unsigned phase=0;phase<8;phase++) {
        unsigned next=(phase+1)&7,overhead=phase==0;
        uint32_t c=1+cost[p+1][next];unsigned choice=1;
        for(unsigned k=3;k<=best[p];k++)if(2+cost[p+k][next]<c){c=2+cost[p+k][next];choice=k;}
        cost[p][phase]=c+overhead;take[p][phase]=(uint8_t)choice;
    }
    f=fopen(argv[2],"wb");CHECK(f);size_t p=0,total=0;
    while(p<n) {
        uint8_t flags=0,tokens[16];unsigned used=0;
        for(unsigned phase=0;phase<8&&p<n;phase++) {
            unsigned k=take[p][phase];
            if(k==1){flags|=1u<<phase;tokens[used++]=in[p];}
            else {unsigned index=(p-distance[p]+0xfee)&4095;tokens[used++]=index&255;tokens[used++]=((index>>4)&240)|(k-3);}
            p+=k;
        }
        CHECK(fwrite(&flags,1,1,f)==1&&fwrite(tokens,1,used,f)==used);total+=used+1;
    }
    CHECK(!fclose(f));CHECK(total==cost[0][0]);
    free(in);free(best);free(distance);free(prev);free(head);free(cost);free(take);return 0;
}
