function y = emf_pll(reset,v,i,direction)
coder.inline('never');
persistent lastCurrent filtered loop
if isempty(loop) || reset
    lastCurrent=i;
    filtered=zeros(2,1,'single');
    loop=zeros(2,1,'single');
end
% 50 us 欧拉电压平衡，L/T = 8 Ω。
raw=v-single(.2)*lastCurrent-single(8)*(i-lastCurrent);
lastCurrent=i;
filtered=filtered+single(.13183)*(raw-filtered);
loop=track_emf(loop,filtered,direction,single(1/(2*pi*450)));
y=loop;
end
