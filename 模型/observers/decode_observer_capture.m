function [speed,angle]=decode_observer_capture(t,dir)
% 串口及旧版 RAM 导出的比较值单位都是 TIM1 计数。angle 为电角度(°)。
assert(isequal(t.sample,(0:height(t)-1)'));
v=single([(2*t.ccr_u_minus_v-t.ccr_w_minus_v)/3,-t.ccr_w_minus_v/sqrt(3)]'.*(t.bus_mv'/2100000));
i=single([(2*t.iu_ma-t.iv_ma-t.iw_ma)/3,(t.iv_ma-t.iw_ma)/sqrt(3)]'/1000);
speed=zeros(4,height(t)); angle=speed;
for id=1:4
    for k=1:height(t)
        y=observer_step(uint8(id),k==1,v(:,k),i(:,k),single(dir));
        angle(id,k)=double(y(1))*180/pi;
        speed(id,k)=double(y(2))*15/pi;
    end
end
end
