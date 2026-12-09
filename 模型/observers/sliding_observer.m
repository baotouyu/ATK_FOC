function y = sliding_observer(reset,v,i,direction)
coder.inline('never');
persistent predicted injection filtered loop
if isempty(loop) || reset
    predicted=i; injection=zeros(2,1,'single');
    filtered=zeros(2,1,'single'); loop=zeros(2,1,'single');
end
% 上一帧的等效控制驱动电流预测，本帧创新生成下一帧的滑模项。
predicted=predicted+single(.125)*(v-single(.2)*predicted-injection);
injection=single(18)*max(single(-1),min(single(1),(predicted-i)/single(3)));
filtered=filtered+single(.13183)*(injection-filtered);
loop=track_emf(loop,filtered,direction,single(1/(2*pi*450)+.0004/6.2));
y=loop;
end
