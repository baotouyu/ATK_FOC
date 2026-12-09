function summary=replay_board_capture()
% 重放实板的逐帧原始电流和已提交 CCR 差，和 OBS RUN 使用同一标度。
root=fileparts(fileparts(fileparts(mfilename('fullpath'))));
names=["EMF_PLL","SMO","Flux","EKF"]; summary=table;
fig=figure('Visible','off'); tiledlayout(2,1);
for dir=[1 -1]
    t=readtable(fullfile(root,'实板记录',sprintf('observer_capture_%+d.csv',dir)));
    assert(isequal(t.sample,(0:4095)'));
    v=single([(2*t.ccr_u_minus_v-t.ccr_w_minus_v)/3,-t.ccr_w_minus_v/sqrt(3)]'.*(t.bus_mv'/2100000));
    i=single([(2*t.iu_ma-t.iv_ma-t.iw_ma)/3,(t.iv_ma-t.iw_ma)/sqrt(3)]'/1000);
    speed=zeros(4,height(t)); angle=speed;
    for id=1:4
        for k=1:height(t)
            y=observer_step(uint8(id),k==1,v(:,k),i(:,k),single(dir));
            angle(id,k)=double(y(1))*180/pi;
            speed(id,k)=double(y(2))*15/pi;
        end
        summary=[summary;table(names(id),dir,angle(id,end),speed(id,end), ...
            median(speed(id,end-999:end)),min(speed(id,end-999:end)),max(speed(id,end-999:end)), ...
            'VariableNames',{'Algorithm','Direction','End_deg','End_rpm','Last50msMedian_rpm','Last50msMin_rpm','Last50msMax_rpm'})]; %#ok<AGROW>
    end
    nexttile; plot(t.sample*.05,speed'); hold on; yline(60*dir,'--'); grid on
    xlabel('采集起点后 (ms)'); ylabel('估算转速 (rpm)'); legend([names,"磁场给定"],'Location','best');
end
dest=fullfile(root,'仿真结果','观测器');
writetable(summary,fullfile(dest,'board_replay.csv')); exportgraphics(fig,fullfile(dest,'board_replay.png'),'Resolution',150); close(fig);
end
