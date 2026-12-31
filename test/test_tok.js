// compare tok() au BASIC d'origine : node test_tok.js source.BAS(ascii) compact.BAS ...
const fs=require("fs"),vm=require("vm");vm.runInThisContext(fs.readFileSync(__dirname+"/../basic.js","utf8").replace(/^const /m,"var "));
const L=b=>{const o=[];let i=3;while(b[i]|b[i+1]){let j=i+4;while(b[j])j+=b[j]==255?2:1;o.push(Buffer.from(b.slice(i+2,j)).toString("hex"));i=j+1}return o};
const a=process.argv.slice(2);for(let k=0;k<a.length;k+=2){const t=fs.readFileSync(a[k]).subarray(128).toString("latin1").replace(/\r/g,""),x=L(fs.readFileSync(a[k+1]).subarray(128)),y=L(tok(t));let d=0;x.forEach((l,i)=>{if(l!=y[i]){d++;console.log(a[k+1],t.split("\n").filter(z=>z)[i].slice(0,90),"\n vrai",l,"\n moi ",y[i])}});console.log(a[k+1].split("/").pop(),x.length,y.length,d?d+" DIFF":"identique")}
