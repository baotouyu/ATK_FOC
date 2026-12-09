function [drive,coast]=analyze_mid_speed()
% 将带电估算与关断后的反电势分别分析。电机为两对极。
root=fileparts(fileparts(fileparts(mfilename('fullpath'))));
dest=fullfile(root,'仿真结果','观测器');
drive=table; coast=table; names=["EMF_PLL","SMO","Flux","EKF"];
fig=figure('Visible','off','Position',[80 80 1100 720]); tiledlayout(2,2);
for rpm=[600 -600]
    stem=fullfile(root,'实板记录',sprintf('observer_mid_%+d',rpm));
    t=readtable([stem '_drive.csv']); c=readtable([stem '_coast.csv']);
    log=fileread([stem '.txt']);
    meta=regexp(log,'OBS DATA rpm=(-?\d+) rows=(\d+) first_seq=(\d+) coast_rows=(\d+)','tokens','once');
    assert(isequal(str2double(meta([1 2 4])),[rpm height(t) height(c)]));
    assert(height(t)==4096 && height(c)==160 && all(diff(c.sequence)==20));
    [speed,angleDeg]=decode_observer_capture(t,sign(rpm));
    offSeq=c.sequence(1); driveTime=(str2double(meta{3})+t.sample-offSeq)/20000;
    assert(all(driveTime<0));
    tail=(height(t)-1999):height(t);
    for id=1:4
        board=regexp(log,sprintf('OBS RUN id=%d frames=4096 angle_mdeg=(-?\\d+) rpm=(-?\\d+)',id),'tokens','once');
        assert(abs(angleDeg(id,end)-str2double(board{1})/1000)<.05 && round(speed(id,end))==str2double(board{2}));
        value=speed(id,tail);
        drive=[drive;table(rpm,names(id),mean(value),std(value),min(value),max(value),speed(id,end), ...
            'VariableNames',{'Command_rpm','Algorithm','Mean_rpm','Std_rpm','Min_rpm','Max_rpm','End_rpm'})]; %#ok<AGROW>
    end
    nexttile; plot(driveTime*1000,speed'); yline(rpm,'--'); grid on;
    xlabel('相对首帧滑行采样 (ms)'); ylabel('带电估速 (rpm)'); legend(names,'Location','best');
    time=(c.sequence-offSeq)/20000;
    volts=[c.u_mv c.v_mv c.w_mv]/1000;
    emf=(2*volts(:,1)-volts(:,2)-volts(:,3))/3 + 1i*(volts(:,2)-volts(:,3))/sqrt(3);
    phi=unwrap(angle(emf));
    for win=[2 10;2 22;2 42;40 80]'
        include=time*1000>=win(1) & time*1000<=win(2);
        fit=polyfit(time(include),phi(include),1);
        residual=phi(include)-polyval(fit,time(include));
        coast=[coast;table(rpm,win(1),win(2),fit(1)*15/pi,sqrt(mean(residual.^2))*180/pi,min(abs(emf(include))), ...
            'VariableNames',{'Command_rpm','Start_ms','End_ms','Fit_rpm','PhaseResidualRMS_deg','MinMagnitude_V'})]; %#ok<AGROW>
    end
    nexttile; plot(time*1000,volts-mean(volts,2)); grid on; xlim([0 90]);
    xlabel('关断后 (ms)'); ylabel('去共模相电压 (V)'); legend('U','V','W');
end
writetable(drive,fullfile(dest,'mid_speed_drive.csv')); writetable(coast,fullfile(dest,'mid_speed_coast.csv'));
exportgraphics(fig,fullfile(dest,'mid_speed_coast.png'),'Resolution',150); close(fig);
end
