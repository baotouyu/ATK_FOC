function y = flux_observer(reset,v,i)
coder.inline('never');
persistent stator previous omega lastI
if isempty(omega) || reset
    stator=single([.021;0])+single(.0004)*i;
    previous=single(0); omega=single(0); lastI=i;
end
% 积分定子磁链，按永磁磁链幅值施加径向校正。
stator=stator+single(50e-6)*(v-single(.2)*lastI);
lastI=i;
rotor=stator-single(.0004)*i;
stator=stator+single(50e-6*120)*(single(1)-min(single(3),norm(rotor)/single(.021)))*rotor;
angle=atan2(rotor(2),rotor(1));
delta=angle-previous;
omega=omega+single(.025)*(atan2(sin(delta),cos(delta))*single(20000)-omega);
previous=angle;
y=[angle;omega];
end
