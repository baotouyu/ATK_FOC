function y = hfi_axis(slopes, amplitude)
%#codegen
% 四列依次为 ±α、±β 的电流斜率(A/s)，输出 [轴角; 相对凸极度]。
Y=(slopes(:,[1 3])-slopes(:,[2 4]))/(2*amplitude);
a=Y(1,1)-Y(2,2); b=Y(2,1)+Y(1,2);
y=[single(.5)*atan2(b,a);hypot(a,b)/max(eps('single'),abs(trace(Y)))];
end
