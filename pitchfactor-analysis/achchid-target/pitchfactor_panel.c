#include "pitchfactor_panel.h"
#include <string.h>

static const int parameters[10]={
  ACH_VOLUME,ACH_CUTOFF,ACH_RESONANCE,ACH_AMOUNT,ACH_DECAY,ACH_ACCENT,
  ACH_FAMILY,ACH_PARAM1,ACH_PARAM2,ACH_SHAPER
};
/* Physical top L->R then bottom L->R; verified stock dump order 9..4,0..3. */
static const int adc_slots[10]={10,9,5,6,7,8,1,2,3,4};

int ach_pf_parameter(int pot) {
  return pot>=0 && pot<ACH_PF_POTS ? parameters[pot] : -1;
}
int ach_pf_adc_slot(int pot) {
  return pot>=0 && pot<ACH_PF_POTS ? adc_slots[pot] : -1;
}
void ach_pf_init(AchPfPanel* s,AchPanel* panel,AchPfContact contact,void* context) {
  memset(s,0,sizeof(*s));
  s->panel=panel;s->contact=contact;s->context=context;
  s->stable=s->candidate=s->encoder_stable=-1;
}
void ach_pf_midi_contact(void* context,int contact,int pressed) {
  AchMidi* midi=(AchMidi*)context;
  if(contact<2)ach_midi_test(midi,contact,pressed);
  else if(pressed)ach_midi_panic(midi);
}
void ach_pf_contacts(AchPfPanel* s,unsigned int received) {
  int buttons=(int)(received&7),encoder=(int)((received>>5)&3);
  int i,delta,previous;
  if(buttons!=s->candidate){s->candidate=buttons;s->count=1;}
  else if(s->count<ACH_PF_BUTTON_SCANS)++s->count;
  if(s->count==ACH_PF_BUTTON_SCANS && buttons!=s->stable) {
    previous=s->stable;s->stable=buttons;
    /* A held contact at startup must be released before it can trigger. */
    if(previous>=0 && s->contact)
      for(i=0;i<3;++i)
        if((previous^buttons)&(1<<i))s->contact(s->context,i,(buttons>>i)&1);
  }
  if(encoder!=s->encoder_stable) {
    previous=s->encoder_stable;s->encoder_stable=encoder;
    if(previous>=0) {
      delta=((encoder^(encoder>>1))-(previous^(previous>>1)))&3;
      if(delta==1 || delta==3) {
        /* Stock application counts four edges; reversed edges cancel contact bounce. */
        s->encoder_delta+=delta==1 ? 1 : -1;
        if(s->encoder_delta==ACH_PF_ENCODER_EDGES || s->encoder_delta==-ACH_PF_ENCODER_EDGES) {
          ach_panel_encoder(s->panel,s->encoder_delta/ACH_PF_ENCODER_EDGES);
          s->encoder_delta=0;
        }
      } else s->encoder_delta=0;
    }
  }
}
void ach_pf_pots(AchPfPanel* s,const unsigned int adc[30]) {
  int i,raw;
  for(i=0;i<ACH_PF_POTS;++i) {
    raw=(int)((adc[adc_slots[i]]>>14)&1023U);
    ach_panel_pot(s->panel,parameters[i],(raw*4095+511)/1023);
  }
}
void ach_pf_pixel(unsigned int words[16],int x,int y,int lit) {
  unsigned int mask=1U<<(4-y+(x/7)*5);
  int word=1+2*(x%7);
  if(lit)words[word]&=0xffffffU^mask;
  else words[word]|=mask;
}
void ach_pf_words_init(unsigned int words[16]) {
  int row;
  for(row=0;row<8;++row) {
    words[2*row]=0xffffffU^(1U<<row);words[2*row+1]=0xffffffU;
  }
}
void ach_pf_led(unsigned int words[16],int led,int lit) {
  /* Original matrix-board table D2C577, packed as row*32+bit. */
  static const unsigned int map[23]={
    0x17,0x55,0x14,0x75,0x74,0x95,0x94,0xb5,0xb4,0xd5,0xd4,0xf5,
    0xf4,0x16,0x36,0x56,0x76,0x96,0xb6,0xd6,0xf6,0x15,0x35
  };
  unsigned int mask=1U<<(map[led]&31);
  int word=1+2*(map[led]>>5);
  if(lit)words[word]&=0xffffffU^mask;
  else words[word]|=mask;
}
void ach_pf_lights(const AchPfPanel* s,unsigned int words[16]) {
  int i,model=s->panel->models[s->panel->family],selected=model;
  int held=s->stable<0 ? 0 : s->stable;
  if(s->panel->family)selected=model==0 ? 2 : model==2 ? 3 : model==3 ? 4 : 5;
  for(i=0;i<10;++i)ach_pf_led(words,ACH_PF_FX1+i,i==selected);
  ach_pf_led(words,ACH_PF_LEFT_GREEN,held&1);
  ach_pf_led(words,ACH_PF_LEFT_RED,0);
  ach_pf_led(words,ACH_PF_MIDDLE_GREEN,held&2);
  ach_pf_led(words,ACH_PF_MIDDLE_RED,0);
  ach_pf_led(words,ACH_PF_RIGHT_GREEN,0);
  ach_pf_led(words,ACH_PF_RIGHT_RED,held&4);
}

/* Hand-drawn 3x5 glyphs, rows packed top to bottom; no firmware font copied. */
static unsigned int glyph(char c) {
  static const unsigned int letters[26]={
    0x2bed,0x6bae,0x3923,0x6b6e,0x79a7,0x79a4,0x396b,
    0x5bed,0x7497,0x126a,0x5bad,0x4927,0x5fed,0x5f7d,
    0x2b6a,0x6ba4,0x2b7b,0x6bad,0x388e,0x7492,0x5b6f,
    0x5b6a,0x5bfd,0x5aad,0x5a92,0x72a7
  };
  static const unsigned int digits[10]={
    0x7b6f,0x2c97,0x62a7,0x628e,0x5bc9,0x798e,0x39ef,0x7292,0x7bef,0x7bce
  };
  if(c>='A' && c<='Z')return letters[c-'A'];
  if(c>='0' && c<='9')return digits[c-'0'];
  if(c=='a')return 0x03eb;
  if(c=='h')return 0x49ed;
  if(c=='i')return 0x2092;
  if(c=='d')return 0x12eb;
  if(c>='a' && c<='z')return letters[c-'a'];
  if(c=='-')return 0x01c0;
  if(c=='?')return 0x6282;
  return 0;
}
static void draw_text(const char* text,unsigned int words[16]) {
  int column,character,word=1,shift=0;
  unsigned int shape,pixels,mask;
  for(character=0;character<ACH_PANEL_TEXT;++character) {
    shape=glyph(text[character]);
    for(column=0;column<4;++column) {
      pixels=column==3 ? 0 : ((shape>>(10-column))&16)|
          ((shape>>(8-column))&8)|((shape>>(6-column))&4)|
          ((shape>>(4-column))&2)|((shape>>(2-column))&1);
      mask=31U<<shift;
      words[word]=(words[word]|mask)^(pixels<<shift);
      word+=2;if(word==15){word=1;shift+=5;}
    }
  }
}
void ach_pf_screen(const AchPanel* panel,unsigned int words[16]) {
  char text[ACH_PANEL_TEXT+1];
  ach_panel_screen(panel,text);
  draw_text(text,words);
}
void ach_pf_audio_status(unsigned int output,unsigned int pcm,unsigned int words[16]) {
  char text[8];
  int i;
  if(output>999U)output=999U;
  if(pcm>99U)pcm=99U;
  text[0]='O';text[4]='P';text[7]=0;
  for(i=3;i>0;--i){text[i]=(char)('0'+output%10U);output/=10U;}
  for(i=6;i>4;--i){text[i]=(char)('0'+pcm%10U);pcm/=10U;}
  draw_text(text,words);
}
