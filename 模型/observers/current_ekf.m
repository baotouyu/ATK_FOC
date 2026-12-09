function y = current_ekf(reset,v,i)
coder.inline('never');
persistent x P
if isempty(P) || reset
    x=[i;single(0);single(0)];
    P=diag(single([.01 .01 1 400]));
end
% 状态 [iα iβ θe ωe]。正弦反电势模型，机械加速度视为过程扰动。
dt=single(50e-6); gain=single(.125); flux=single(.021);
a=x(3); w=x(4); s=sin(a); c=cos(a);
x(1:2)=x(1:2)+gain*(v-single(.2)*x(1:2)-flux*w*[-s;c]);
x(3)=a+dt*w;
F=eye(4,'single'); F(1,1)=single(.975); F(2,2)=F(1,1);
F(1:2,3)=gain*flux*w*[c;s]; F(1:2,4)=gain*flux*[s;-c]; F(3,4)=dt;
P=F*P*F'+diag(single([.0001 .0001 1e-8 .08]));
R=single(.0025); S=P(1:2,1:2)+R*eye(2,'single');
% 两个测量量的对称创新矩阵，显式解 2×2。
K=P(:,1:2)*[S(2,2) -S(1,2);-S(2,1) S(1,1)]/(S(1,1)*S(2,2)-S(1,2)*S(2,1));
x=x+K*(i-x(1:2)); x(3)=atan2(sin(x(3)),cos(x(3)));
A=eye(4,'single'); A(:,1:2)=A(:,1:2)-K;
P=A*P*A'+R*(K*K'); P=(P+P')*single(.5);
y=x(3:4);
end
