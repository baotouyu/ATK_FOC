function y = track_emf(state,e,direction,lag)
coder.inline('never');
% 归一化相位鉴别，低反电势时停止积分。二阶 PLL，自然频率 150 rad/s。
dt=single(50e-6);
angle=state(1); omega=state(2);
if sum(e.*e)>single(.12^2) && direction~=0
    target=atan2(-direction*e(1),direction*e(2))+atan(omega*lag);
    diff=target-angle;
    err=atan2(sin(diff),cos(diff));
    omega=max(single(-900),min(single(900),omega+dt*single(22500)*err));
    angle=angle+dt*(omega+single(212)*err);
else
    angle=angle+dt*omega;
end
y=[atan2(sin(angle),cos(angle));omega];
end
