#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "encoding.h"
int main(void){ char out[64]; const char in[]="Caf\x8e\rline\x1b""1F600\x1c."; long n=Enc_EncodeText(in,sizeof(in)-1,out,64);
  const char want[]="Caf\xc3\xa9\nline\xf0\x9f\x98\x80."; assert(n==(long)sizeof(want)-1 && !memcmp(out,want,n)); puts("enc ok"); return 0; }
