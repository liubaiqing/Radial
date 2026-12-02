const {mathjax} = require("mathjax-full/js/mathjax.js");
const {TeX} = require("mathjax-full/js/input/tex.js");
const {SVG} = require("mathjax-full/js/output/svg.js");
const {liteAdaptor} = require("mathjax-full/js/adaptors/liteAdaptor.js");
const {RegisterHTMLHandler} = require("mathjax-full/js/handlers/html.js");
require("mathjax-full/js/input/tex/ams/AmsConfiguration.js");
const adaptor = liteAdaptor();
RegisterHTMLHandler(adaptor);
const input = new TeX({packages:["base","ams"],formatError: (_, error) => { throw error; }});
const doc = mathjax.document("", {InputJax:input,OutputJax:new SVG({fontCache:"none"})});
require("readline").createInterface({input:process.stdin}).on("line", line=>{
    let req;
    try {
        req=JSON.parse(line);
        const svg=adaptor.firstChild(doc.convert(req.text,{display:true}));
        const result=adaptor.outerHTML(svg).replaceAll("currentColor",req.color);
        console.log(JSON.stringify({id:req.id,text:req.text,svg:result}));
    } catch (error) {console.log(JSON.stringify({id:req?.id,text:req?.text,error:String(error)}));}
});
