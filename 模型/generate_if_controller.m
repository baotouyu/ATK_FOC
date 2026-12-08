function generate_if_controller
% 用 Embedded Coder 重新生成固件引用的 I-F 控制器。
modelDir = fileparts(mfilename('fullpath'));
model = 'AtkIfDeploy';
component = 'AtkIfControl';
originalDir = pwd;
restoreDir = onCleanup(@() cd(originalDir));
cd(modelDir);
load_system(model);
if strcmp(get_param(model, 'Dirty'), 'on')
    error('请先保存部署模型，使固件和磁盘上的模型版本一致。');
end
dict = Simulink.data.dictionary.open(get_param(model, 'DataDictionary'));
design = getSection(dict, 'Design Data');
assert(isequal(getValue(getEntry(design, 'IFMode')), true), '此部署接口只支持 I-F 模式。');
assert(abs(double(getValue(getEntry(design, 'TsCurrent'))) - 50e-6) < 1e-11, ...
    '控制器周期必须与固件的 50 微秒采样周期一致。');

originalConfig = Simulink.fileGenControl('getConfig');
restoreConfig = onCleanup(@() Simulink.fileGenControl('setConfig', 'config', originalConfig));
work = tempname;
Simulink.fileGenControl('set', 'CacheFolder', fullfile(work, 'cache'), ...
    'CodeGenFolder', fullfile(work, 'code'), 'createDir', true);
slbuild([model '/' component]);
source = fullfile(work, 'code', [component '_ert_rtw']);
dest = fullfile(modelDir, '..', 'firmware', 'control', 'generated');
files = {'AtkIfControl.c', 'AtkIfControl.h', 'AtkIfControl_types.h', 'rtwtypes.h'};
for i = 1:numel(files)
    assert(isfile(fullfile(source, files{i})), '缺少生成文件 %s', files{i});
end
for i = 1:numel(files)
    copyfile(fullfile(source, files{i}), fullfile(dest, files{i}));
end
fprintf('已更新固件控制器源码。生成报告位于 %s\n', fullfile(source, 'html'));
end
