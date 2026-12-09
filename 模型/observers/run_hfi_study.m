function stats=run_hfi_study(resultDir)
% 锁轴脉冲试验。每帧 50 us，α+、α−、β+、β−，16 组同步平均。
stream=RandStream('mt19937ar','Seed',407); stats=table;
dt=50e-6; R=.2; amplitude=1; pulses=[1 -1 0 0;0 0 1 -1];
for Lq=[.0004 .00042 .0006]
    for noise=[0 .01]
        for degrees=0:15:165
            a=degrees*pi/180; rot=[cos(a) -sin(a);sin(a) cos(a)];
            invL=rot*diag(1./[.0004 Lq])*rot';
            current=[0;0]; slopes=zeros(2,4);
            for cycle=1:16
                for k=1:4
                    before=current;
                    current=before+dt*invL*(amplitude*pulses(:,k)-R*before);
                    measured=current-before+sqrt(2)*noise*randn(stream,2,1);
                    slopes(:,k)=slopes(:,k)+measured/(dt*16);
                end
            end
            y=hfi_axis(single(slopes),single(amplitude));
            err=atan2(sin(2*(y(1)-a)),cos(2*(y(1)-a)))*90/pi;
            stats=[stats;table(Lq,noise,degrees,double(y(2)),double(err),y(2)>.06, ...
                'VariableNames',{'Lq_H','Noise_A','TrueAxis_deg','Contrast','AxisError_deg','Accepted'})]; %#ok<AGROW>
        end
    end
end
writetable(stats,fullfile(resultDir,'hfi.csv'));
end
