function summary = study_pll_rate()
% 同一组 20 kHz 实板 ADC 帧，比较低频旁路与原锁相环的差异。
root=fileparts(fileparts(fileparts(mfilename('fullpath'))));
summary=table;
for rpm=[600 -600 60 -60]
    if abs(rpm)==600
        name=sprintf('observer_mid_%+d_drive.csv',rpm);
    else
        name=sprintf('observer_capture_%+d.csv',sign(rpm));
    end
    t=readtable(fullfile(root,'实板记录',name));
    [refRpm,refDeg]=decode_observer_capture(t,sign(rpm));
    v=[(2*t.ccr_u_minus_v-t.ccr_w_minus_v)/3,-t.ccr_w_minus_v/sqrt(3)].*(t.bus_mv/2100000);
    i=[(2*t.iu_ma-t.iv_ma-t.iw_ma)/3,(t.iv_ma-t.iw_ma)/sqrt(3)]/1000;
    for stride=[5 10 20]
        dt=stride/20000;
        ends=(1+stride):stride:height(t);
        last=i(1,:);
        emf=[0 0]; theta=0; omega=0;
        angle=zeros(size(ends)); speed=angle;
        alpha=1-exp(-2*pi*450*dt);
        for k=1:numel(ends)
            n=ends(k); rows=n-stride+1:n;
            raw=mean(v(rows,:),1)-.2*mean(i(rows-1,:),1)-(.0004/dt)*(i(n,:)-last);
            last=i(n,:);
            emf=emf+alpha*(raw-emf);
            error=0;
            if sum(emf.^2)>.12^2
                % 区间积分位于中点，离散低通的低频群延迟约为 (1-alpha)/alpha 帧。
                lag=dt*(.5+(1-alpha)/alpha);
                target=atan2(-sign(rpm)*emf(1),sign(rpm)*emf(2))+atan(omega*lag);
                error=atan2(sin(target-theta),cos(target-theta));
                omega=max(-900,min(900,omega+dt*22500*error));
            end
            theta=theta+dt*(omega+212*error);
            theta=atan2(sin(theta),cos(theta));
            angle(k)=theta*180/pi; speed(k)=omega*15/pi;
        end
        late=ends>height(t)-2000;
        delta=deg2rad(angle(late)-refDeg(1,ends(late)));
        angleRMS=sqrt(mean(rad2deg(atan2(sin(delta),cos(delta))).^2));
        diffRMS=sqrt(mean((speed(late)-refRpm(1,ends(late))).^2));
        summary=[summary;table(rpm,1/dt,mean(speed(late)),std(speed(late)),angleRMS,diffRMS, ...
            'VariableNames',{'Command_rpm','Rate_Hz','Mean_rpm','Std_rpm','AngleVs20kRMS_deg','SpeedVs20kRMS_rpm'})]; %#ok<AGROW>
    end
end
writetable(summary,fullfile(root,'仿真结果','观测器','pll_rate.csv'));
end
