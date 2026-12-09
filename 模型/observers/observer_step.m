function y = observer_step(kind, reset, v, i, direction)
%#codegen
% v 表示在上一采样区间施加的 αβ 电压，i 为该区间末电流。
% y = [电角度(rad); 电角速度(rad/s)]。direction 为 I-F 期望转向。
switch kind
    case 1
        y = emf_pll(reset,v,i,direction);
    case 2
        y = sliding_observer(reset,v,i,direction);
    case 3
        y = flux_observer(reset,v,i);
    otherwise
        y = current_ekf(reset,v,i);
end
end
