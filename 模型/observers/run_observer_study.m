function stats = run_observer_study()
% 在临时台架副本打开三相电流日志，原 SLX、数据字典保持原样。
here=fileparts(mfilename('fullpath'));
modelDir=fileparts(here); resultDir=fullfile(fileparts(modelDir),'仿真结果','观测器');
if ~isfolder(resultDir), mkdir(resultDir); end
originalPath=path; restorePath=onCleanup(@()path(originalPath)); %#ok<NASGU>
addpath(modelDir,here);
work=tempname; mkdir(work);
[~,uniqueName]=fileparts(work);
model=matlab.lang.makeValidName(['Obs_' uniqueName]);
model=model(1:min(end,namelengthmax));
copyfile(fullfile(modelDir,'PMSM_FOC_Bench.slx'),fullfile(work,[model '.slx']));
addpath(work);
load_system(fullfile(work,[model '.slx']));
cleanup=onCleanup(@()close_system(model,0)); %#ok<NASGU>
ph=get_param([model '/PMSM_Plant'],'PortHandles');
port=str2double(get_param([model '/PMSM_Plant/Iabc_A'],'Port'));
set_param(ph.Outport(port),'DataLogging','on','DataLoggingNameMode','Custom','DataLoggingName','phase');
names=["EMF_PLL","SMO","Flux","EKF"]; stats=table;
for direction=[1 -1]
    changes=[.36 600;.86 2800;1.85 600;2.52 60];
    changes(:,2)=direction*changes(:,2);
    in=Simulink.SimulationInput(model).setVariable('IFMode',true).setVariable('IFCurrent',4.5) ...
        .setVariable('BusVoltage',23).setVariable('IFLoadTorque',0).setVariable('TargetRPM',60*direction) ...
        .setVariable('CommandChanges',changes).setModelParameter('StopTime','3.15','SignalLogging','on');
    out=sim(in);
    phase=out.logsout.getElement('phase').Values;
    time=phase.Time; assert(max(abs(diff(time)-50e-6))<1e-9);
    currents=reshape(phase.Data,3,[]); duty=reshape(out.dutyTrace.Data,3,[]);
    truth=reshape(out.startupTrace.Data,6,[]);
    assert(isequal(time,out.startupTrace.Time,out.dutyTrace.Time));
    clarke=[2/3 -1/3 -1/3;0 1/sqrt(3) -1/sqrt(3)];
    volts=23*clarke*duty(:,[1 1:end-1]);
    for noisy=[false true]
        stream=RandStream('mt19937ar','Seed',407);
        i=currents; v=volts;
        if noisy
            i=i+.035*randn(stream,size(i))+[.025;-.015;.005];
            v=v+clarke*(.12*sign(currents)); % 重构电压偏差试验
        end
        i=single(clarke*i); v=single(v); err=zeros(4,numel(time)); rpm=err;
        for idx=1:4
            for k=1:numel(time)
                y=observer_step(uint8(idx),k==1,v(:,k),i(:,k),single(direction));
                err(idx,k)=atan2(sin(double(y(1))-truth(6,k)),cos(double(y(1))-truth(6,k)))*180/pi;
                rpm(idx,k)=double(y(2))*60/(2*pi*2);
            end
            assert(all(isfinite([err(idx,:) rpm(idx,:)])));
            for row=[.25 .35 60;.72 .85 600;1.66 1.84 2800;2.34 2.51 600;2.95 3.15 60]'
                mask=time>=row(1) & time<=row(2); ang=err(idx,mask);
                speedError=rpm(idx,mask)-truth(5,mask);
                rec=table(names(idx),direction,noisy,row(1),row(3),sqrt(mean(ang.^2)),max(abs(ang)),sqrt(mean(speedError.^2)), ...
                    'VariableNames',{'Algorithm','Direction','Disturbed','From_s','CommandAbs_rpm','AngleRMS_deg','AngleMax_deg','SpeedRMS_rpm'});
                stats=[stats;rec]; %#ok<AGROW>
            end
        end
        if noisy
            fig=figure('Visible','off'); tiledlayout(2,1);
            nexttile; plot(time,[truth(5,:);rpm]'); ylabel('转速 (rpm)'); legend(["转子",names],'Location','best'); grid on
            nexttile; plot(time,err'); ylabel('电角度误差 (°)'); xlabel('时间 (s)'); grid on
            exportgraphics(fig,fullfile(resultDir,sprintf('observer_%+d.png',direction)),'Resolution',150); close(fig);
        end
    end
end
writetable(stats,fullfile(resultDir,'tracking.csv'));
run_hfi_study(resultDir);
end
