import fs from 'node:fs';
import path from 'node:path';
import crypto from 'node:crypto';
import {spawnSync} from 'node:child_process';
import {fileURLToPath} from 'node:url';
const root=path.resolve(path.dirname(fileURLToPath(import.meta.url)),'..');
const release=path.join(root,'release');fs.mkdirSync(release,{recursive:true});
const hash=file=>crypto.createHash('sha256').update(fs.readFileSync(file)).digest('hex');
for(const arch of ['x64','x86']){
  const folder=path.join(release,'components',arch);fs.mkdirSync(folder,{recursive:true});
  for(const file of ['IDMInput.dll','IDMControl.exe'])fs.copyFileSync(path.join(root,'build',arch,file),path.join(folder,file));
}
for(const file of ['使用指南.md','验收与限制.md','第三方声明.md'])fs.copyFileSync(path.join(root,'docs',file),path.join(release,file));
// .NET ZIP preserves Unicode paths on Windows, including this project's folder.
const zip=spawnSync('powershell.exe',['-NoProfile','-NonInteractive','-Command',"Compress-Archive -LiteralPath 'native','scripts','tools','installer','tests','data','docs','规格','.gitignore','.gitattributes','README.md','LICENSE.txt' -DestinationPath 'release\\IDMInput-0.1.2-alpha-Source.zip' -Force -ErrorAction Stop"],{cwd:root,stdio:'pipe'});
if(zip.status!==0)throw new Error(`源码归档失败: ${zip.stderr?.toString()}`);
const files=[];function walk(folder){for(const name of fs.readdirSync(folder)){const file=path.join(folder,name);if(fs.statSync(file).isDirectory())walk(file);else if(name!=='SHA256SUMS.txt'&&name!=='校验和与版本.json')files.push({path:path.relative(release,file).replaceAll('\\','/'),bytes:fs.statSync(file).size,sha256:hash(file)});}}
walk(release);
for(const arch of ['x64','x86'])for(const kind of ['engine','tsf']){const report=JSON.parse(fs.readFileSync(path.join(root,`记录/${kind}-${arch}.json`),'utf8'));if(report.failed!==0||report.fatalHresult)throw new Error(`${arch} ${kind} 验收失败`);}
const manifest={product:'IDM 中英学习输入法',version:'0.1.2-alpha',signed:false,target:'Windows x64; x86 TIP included',scope:'native TSF Alpha, not final 1.0',components:files,realApplicationCompatibilityVerified:false};
fs.writeFileSync(path.join(release,'校验和与版本.json'),JSON.stringify(manifest,null,2)+'\n');
fs.writeFileSync(path.join(release,'SHA256SUMS.txt'),files.map(f=>`${f.sha256}  ${f.path}`).join('\n')+'\n');
console.log(JSON.stringify({releaseFiles:files.length,installerBytes:fs.statSync(path.join(release,'IDMInput-0.1.2-alpha-Setup.exe')).size}));
