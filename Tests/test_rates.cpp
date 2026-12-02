#include "../Source/ErhuEngine.h"
#include <cstdio>
static double mag (const std::vector<double>& x, int a, int n, double fr, int fs)
{ double re=0,im=0; for(int i=0;i<n;++i){double w=0.5-0.5*std::cos(2*erhu::kPi*i/n),ph=2*erhu::kPi*fr*(a+i)/fs; re+=w*x[(size_t)(a+i)]*std::cos(ph); im-=w*x[(size_t)(a+i)]*std::sin(ph);} return std::sqrt(re*re+im*im);}
int main()
{
    for (int fs : {44100, 48000, 96000}) for (int lo : {62}) {
        int tot=0,bad=0; double errSum=0,errMax=0; int errN=0;
        for (float human : {0.0f,0.5f,1.0f}) for (int vel : {127,100,70,40,20,8}) {
            erhu::Engine e; e.params.human=human; e.params.vibAuto=25; e.prepare(fs); e.setModWheel(0.5);
            std::vector<double> x; std::vector<std::pair<double,int>> ons; double t=0.1,offT=-1; int next=0,cur=-1; const int hi=93;
            const int N=(int)((0.3*(hi-lo+2)+1)*fs);
            for(int n=0;n<N;++n){ double now=(double)n/fs;
                if(offT>=0&&now>=offT){e.noteOff(cur);offT=-1;}
                if(next<=hi-lo&&now>=t){cur=lo+next;e.noteOn(cur,vel);ons.push_back({now,cur});offT=now+0.28;t+=0.3;++next;}
                x.push_back(e.tick()); }
            for(auto&o:ons){ double f=440*std::pow(2.0,(o.second-69)/12.0); int a=(int)((o.first+0.10)*fs), n=(int)(4096.0*fs/44100);
                double best=0,bc=0; for(double c=-80;c<=80;c+=4){double m=mag(x,a,n,f*std::pow(2.0,c/1200),fs); if(m>best){best=m;bc=c;}}
                double m2=0; for(double c=-80;c<=80;c+=8) m2=std::max(m2,mag(x,a,n,2*f*std::pow(2.0,c/1200),fs));
                ++tot; if(best<0.25*m2) ++bad; else if (vel>=40 && human==0.0f) { errSum+=bc; errMax=std::max(errMax,std::fabs(bc)); ++errN; } } }
        printf("fs %6d : short back-to-back, range D4-A6: %d / %d flipped (%.1f%%);  pitch offset (no humanize, vibrato centre) mean %+.1f cents, max %.0f\n", fs,bad,tot,100.0*bad/tot, errSum/errN, errMax);
    }
}
