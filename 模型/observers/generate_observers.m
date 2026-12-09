function generate_observers()
% 生成与仿真相同的单精度估算内核。所有状态占用静态内存。
here=fileparts(mfilename('fullpath')); old=pwd;
restore=onCleanup(@()cd(old)); %#ok<NASGU>
cd(here);
cfg=coder.config('lib','ecoder',true); cfg.GenCodeOnly=true;
cfg.TargetLang='C'; cfg.GenerateReport=false;
cfg.HardwareImplementation.ProdHWDeviceType='ARM Compatible->ARM Cortex-M';
cfg.EnableDynamicMemoryAllocation=false;
work=tempname;
codegen('-config',cfg,'observer_step','-args',{uint8(0),false,zeros(2,1,'single'),zeros(2,1,'single'),single(1)}, ...
    'hfi_axis','-args',{zeros(2,4,'single'),single(1)},'-d',work);
dest=fullfile(fileparts(fileparts(here)),'firmware','control','observers','generated');
if ~isfolder(dest),mkdir(dest);end
copyfile(fullfile(work,'*.c'),dest);
copyfile(fullfile(work,'*.h'),dest);
end
