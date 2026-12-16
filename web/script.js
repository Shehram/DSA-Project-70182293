const $=id=>document.getElementById(id)
const categories=['Mobile Phones','Laptops','Wallets','Student Card','Bank Card','Other ID Cards','Keys','Bags','Watches','Earbuds & Headphones','Books & Notebooks','Documents','Clothing','Chargers','Water Bottles','Eyeglasses','Perfume','Other']
let state,me,screen='Browse',tab='All items',order='new',filters={},query='',expanded=true
let uploads=[],currentChat=0,busy=false,revision=0,timer
const esc=x=>String(x??'').replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]))
const btn=(title,action,style='')=>`<button type="button" class="${style}" onclick="${action}">${title}</button>`
const stamp=t=>new Date(t*1000).toLocaleString()
const get=id=>state.items.find(r=>r.id===id)
const claim=id=>state.claims.find(c=>c.id===id)
const options=(list,value)=>list.map(v=>`<option ${v===value?'selected':''}>${esc(v)}</option>`).join('')
const tag=r=>`<span class="tag ${r.type}">${r.type}</span> <small>#${r.id} · ${r.status}</small>`
function tell(text){
 clearTimeout(timer)
 if($('modal').open && $('error')) $('error').textContent=text
 else {$('toast').textContent=text;timer=setTimeout(()=>$('toast').textContent='',4000)}
}
function closeBox(){currentChat=0;$('modal').close();$('content').innerHTML='';uploads=[]}
$('modal').oncancel=()=>{currentChat=0;uploads=[]}
function box(title,html){
 currentChat=0;uploads=[]
 $('content').innerHTML=`<div class="row"><h2 class="spacer">${esc(title)}</h2>${btn('✕','closeBox()','plain')}</div>${html}<div class="error" role="alert" id="error"></div>`
 if(!$('modal').open)$('modal').showModal()
 $('modal').scrollTop=0
}
async function refresh(poll=false){
 const version=++revision
 const res=await fetch('/api?order='+order)
 const next=await res.json()
 if(!res.ok)throw Error(next.error)
 if(version!==revision)return
 if(poll && JSON.stringify(next)===JSON.stringify(state))return
 const old=state;state=next;me=state.user?.id
 if(!me && screen!=='Browse')screen='Browse'
 if(poll && old.user?.id!==me)closeBox()
 nav()
 if(!poll || !old || screen!=='Browse' || old.user?.id!==me)render()
 else if(JSON.stringify(old.items)!==JSON.stringify(state.items))listing()
 if(currentChat && $('modal').open){
   const c=claim(currentChat)
   if(!c){closeBox();tell('This report was removed.');return}
   const prev=old.claims.find(v=>v.id===c.id)
   if(prev?.status!==c.status)chat(c.id)
   else {if(state.notes.some(n=>n.claim===c.id&&!n.read))markSeen(c.id);thread(c);$('decisions').innerHTML=decisions(c)}
 }
}
async function act(op,data={},after){
 if(busy)return
 busy=true;revision++
 const submitting=document.querySelector('#editor .primary,#send .primary')
 const oldLabel=submitting?.textContent
 if(submitting){
  submitting.disabled=true
  submitting.textContent=op==='login'?'Signing in…':op==='register'?'Creating account…':'Saving…'
 }
 try{
  const res=await fetch('/api',{method:'POST',headers:{'Content-Type':'application/json','X-Evora':'1'},body:JSON.stringify({...data,op})})
  const result=await res.json()
  if(!res.ok)throw Error(result.error)
  closeBox()
  await refresh()
  if(after)after()
  else if(op!=='read')tell(({publish:'Report saved',claim:'Claim submitted',delete:'Report removed',confirm:'Confirmation saved',login:'Signed in',register:'Account created',logout:'Signed out'})[op]||'Saved')
 }catch(e){tell(e.message)}finally{busy=false;if(submitting){submitting.disabled=false;submitting.textContent=oldLabel}}
}
function nav(){
 const unread=state.notes.filter(n=>!n.read).length
 $('nav').innerHTML=btn('EVORA',"go('Browse')",'brand')+`<div class="links">${['Browse','Report Item','My Reports','My Claims','Chats'].map(s=>btn(s==='Chats'&&unreadChats()?`Chats (${unreadChats()})`:s,`go('${s}')`,screen===s?'active':'')).join('')}</div><div class="spacer"></div>`+
 (me?`<button class="plain bell" aria-label="Notifications" onclick="toggleNotes()"><svg width="24" height="24" fill="none" stroke="currentColor" stroke-width="1.8" viewBox="0 0 24 24"><path d="M6 9a6 6 0 0 1 12 0v5l2 3H4l2-3zM10 20q2 3 4 0"/></svg>${unread?`<b>${unread}</b>`:''}</button>`+btn((state.user.avatar?`<img class="avatar" src="${imageURL(state.user.avatar)}" alt="">`:'')+'Profile','profile()','primary account'):btn('Sign In','auth()','primary'))+`<div class="panel" hidden id="notes"></div>`
}
function toggleNotes(){
 const n=$('notes')
 n.hidden=!n.hidden
 n.innerHTML='<strong>Notifications</strong>'+btn('Mark all as read',"act('read')",'plain')+
 (state.notes.slice().reverse().map(x=>btn((x.read?'':'● ')+esc(x.text)+`<small>${stamp(x.at)}</small>`,`openNote(${x.id})`)).join('')||'<p>No notifications yet</p>')
}
function openNote(id){
 const n=state.notes.find(x=>x.id===id)
 act('read',{id},()=>claim(n.claim)?chat(n.claim):detail(n.report))
}
function go(s){
 closeBox()
 if(!me && s!=='Browse')return auth(false,()=>go(s))
 if(s==='Report Item')return report()
 if(s==='Browse'){filters={};query='';tab='All items';if(order==='old')state.items.reverse();order='new'}
 screen=s;nav();render()
}
function unreadChats(){
 return state.claims.filter(c=>state.notes.some(n=>n.claim===c.id&&!n.read)).length
}
function inbox(){
 const latest=c=>c.messages.at(-1)?.at||c.at
 const chats=[...state.claims]
 for(let i=1;i<chats.length;i++){
  let j=i
  while(j>0&&latest(chats[j])>latest(chats[j-1])){
   const tmp=chats[j];chats[j]=chats[j-1];chats[j-1]=tmp;j--
  }
 }
 $('page').innerHTML='<h1>Chats</h1><p class="muted">Private conversations about lost and found items</p>'+
  (chats.map(c=>{
    const r=get(c.report),last=c.messages.at(-1)
    const fresh=state.notes.some(n=>n.claim===c.id&&!n.read)
    const snippet=last?(last.sender===me?'You: ':'')+(last.text||'Photo'):c.details
    return `<button class="conversation" onclick="chat(${c.id})">${r.images.length?`<img src="${imageURL(r.images[0])}" alt="">`:'<span class="initial">#</span>'}
    <span class="summary"><strong>${esc(c.peer)} · ${esc(r.name)}</strong><small>${esc(snippet)}</small></span>
    <span>${fresh?'<span class="tag">New</span>':esc(c.status)}<small>${stamp(latest(c))}</small></span></button>`
  }).join('')||'<div class="panel empty"><h2>No conversations yet</h2><p>Open a report and choose I found this or Message finder.</p>'+btn('Browse items',"go('Browse')",'primary')+'</div>')
}
function render(){
 if(screen==='Chats')return inbox()
 if(screen==='My Claims'){
  $('page').innerHTML='<h1>My Claims</h1>'+ (state.claims.filter(c=>c.status!=='Chat'&&c.status!=='Closed'&&!isFinder(c)).map(c=>claimLink(c)).join('')||'<p>No claims submitted yet.</p>')
  return
 }
 if(screen==='My Reports'){
  $('page').innerHTML='<div class="row"><h1 class="spacer">My Reports</h1>'+btn('+ Report Item','report()','primary')+'</div><p>Open a report to review matches and incoming claims.</p><div id="list"></div>'
  return listing()
 }
 $('page').innerHTML=`<form class="search" id="search"><input aria-label="Search reports" type="search" value="${esc(query)}" placeholder="Search wallets, keys, ID cards…"><button class="primary">Search</button></form>
 <div class="row"><div class="tabs">${['All items','Lost','Found','Returned'].map(t=>btn(t,`tab='${t}';render()`,tab===t?'active':'')).join('')}</div><span class="spacer"></span>
 <span class="muted">Sort by</span><select aria-label="Sort by" class="sort" onchange="order=this.value;refresh().catch(e=>tell(e.message))"><option value="new">Newest first</option><option value="old" ${order==='old'?'selected':''}>Oldest first</option></select></div>
 <details ${expanded?'open':''} ontoggle="expanded=this.open"><summary>Filters</summary><form id="filters">
 <div class="filters">${choice('category','Category',categories,filters.category,true)}${choice('location','Campus location',state.locations,filters.location,true)}
 ${input('colour','Colour','text',false,filters.colour)}${input('from','From date','date',false,filters.from)}${input('to','To date','date',false,filters.to)}</div>
 <div class="actions"><button class="primary">Apply filters</button>${btn('Reset filters',"filters={};query='';tab='All items';render()")}</div></form></details><div id="list"></div>`
 $('search').onsubmit=e=>{e.preventDefault();query=e.target[0].value.trim();listing()}
 $('filters').onsubmit=e=>{e.preventDefault();filters=values(e.target);listing()}
 listing()
}
// The private viewer passes photos in memory only. They never go into the API.
const localPhotos = new Map()
function imageURL(filename){return localPhotos.get(filename)||'/media/'+filename+'?v=6'}
if(location.hash.startsWith('#local-') && window.opener){
 const key=location.hash.slice(7)
 const source=window.opener
 window.addEventListener('message',function receive(event){
  if(event.origin!=='null'||event.source!==source||event.data?.key!==key)return
  window.removeEventListener('message',receive)
  for(const [name,uri] of Object.entries(event.data.cards)){
   if(!/^data:image\/jpeg;base64,/.test(uri))continue
   const raw=atob(uri.split(',')[1])
   localPhotos.set(name,URL.createObjectURL(new Blob([Uint8Array.from(raw,c=>c.charCodeAt(0))],{type:'image/jpeg'})))
  }
  history.replaceState(null,'','/')
  window.opener=null
  if(state)render()
 })
 source.postMessage(key,'*')
}
function listing(){
 const own=screen==='My Reports'
 const rows=state.items.filter(r=>{
  if(own)return r.owner===me
  const f=filters
  return (tab==='All items'||(tab==='Returned'?r.status==='Returned':r.status!=='Returned'&&r.type===tab)) && (!f.from||r.date>=f.from)&&(!f.to||r.date<=f.to)
   && ['category','location','colour'].every(k=>!f[k]||f[k].toLowerCase()===r[k].toLowerCase())
   && (query.replace(/^#/,'')===String(r.id)||[r.name,r.description,r.location,r.category,r.brand,r.exact].join(' ').toLowerCase().includes(query.toLowerCase()))
 })
 $('list').innerHTML=`<p class="muted" style="margin-top:20px">${rows.length} item${rows.length===1?'':'s'}</p>`+(rows.length?
 `<div class="cards">${rows.map(r=>`<article>${r.images.length?`<img class="cover" loading="lazy" src="${imageURL(r.images[0])}" alt="${esc(r.name)}">`:`<div class="noimage">${esc(r.category)}</div>`}
 <div class="pad"><div class="row">${tag(r)}</div><h3>${esc(r.name)}</h3><p class="snippet">${esc(r.description)}</p><p class="where">${esc(r.location)} · ${new Date(r.date+"T12:00").toLocaleDateString("en-GB",{day:"numeric",month:"short",year:"numeric"})}</p>
 ${btn(own?'Manage report':'View details',`detail(${r.id})`)}${own?'':contactButtons(r)}${own?`<small>${state.claims.filter(c=>c.report===r.id).length} claims · ${r.matches.length} suggestions</small>`:''}</div></article>`).join('')}</div>`:
 `<div class="panel empty"><h2>${state.items.length?'No matching reports':'No reports yet'}</h2><p>${state.items.length?'Try another search or add a report.':'Be the first to publish a campus report.'}</p>${btn('+ Report Item',"go('Report Item')",'primary')}</div>`)
}
function input(key,label,type='text',required=true,value=''){
 return `<label>${label}<input name="${key}" type="${type}" ${required?'required':''} ${type==='password'?'minlength="8" maxlength="128"':'maxlength="120"'} ${type==='date'?'max="'+state.today+'"':''} value="${esc(value)}"></label>`
}
function choice(key,label,list,value='',all=false){
 const custom=value && !list.includes(value)
 return `<label>${label}<select name="${key}" ${all?'':'required'} onchange="this.nextElementSibling.hidden=this.value!=='Other';this.nextElementSibling.required=!this.nextElementSibling.hidden"><option value="">${all?'All':'Select…'}</option>${options(list,custom?'Other':value)}</select><input name="${key}Custom" placeholder="Enter ${key}" maxlength="120" ${custom?'required':'hidden'} value="${custom?esc(value):''}"></label>`
}
function values(form){
 const v=Object.fromEntries(new FormData(form))
 for(const k of ['location','category']){
  if(v[k]==='Other')v[k]=v[k+'Custom'].trim()
  delete v[k+'Custom']
 }
 return v
}
function form(title,fields,label,handler,extra=''){
 box(title,`<form id="editor"><div class="grid">${fields}</div><div class="actions"><button class="primary">${label}</button>${extra}</div></form>`)
 $('editor').onsubmit=e=>{e.preventDefault();handler(values(e.target))}
}
function auth(reg=false,resume=null){
 const pwd=(key,title)=>`<label class="full">${title}<span class="pwd"><input type="password" name="${key}" required maxlength="128" minlength="8" autocomplete="${reg?'new-password':'current-password'}"><button type="button" onclick="const f=this.previousElementSibling;f.type=f.type==='password'?'text':'password';this.textContent=f.type==='password'?'Show':'Hide'">Show</button></span></label>`
 const fields=reg?
 input('name','Name (optional)','text',false)+input('sap','SAP ID (optional)','text',false)+`<div class="full">${input('email','Email','email')}<small>Preferably use your university email.</small></div>`+pwd('password','Password · 8+ characters')+pwd('confirm','Confirm password'):
 `<div class="full">${input('login','Email or SAP ID')}<small>You can sign in with just your email and password.</small></div>`+pwd('password','Password')
 form(reg?'Create student account':'Sign in',fields,reg?'Register':'Sign In',v=>{
  if(reg && v.confirm!==v.password)return tell('Passwords do not match.')
  act(reg?'register':'login',v,resume)
 },btn(reg?'Back to sign in':'Create account','switchAuth()','plain'))
 window.switchAuth=()=>auth(!reg,resume)
 const key=$('editor').elements[reg?'email':'login']
 key.autocomplete='username'
 key.autocapitalize='none'
 key.focus()
}
function profile(){
 const u=state.user
 form('My profile',`<div class="full identity"><div id="portrait"></div><div><strong>${esc(u.name)}</strong><small>${esc(u.email)}</small>${u.sap?`<small>SAP ID · ${esc(u.sap)}</small>`:''}</div></div>`+
 input('name','Name (optional)','text',false,u.name)+input('phone','Phone number (optional)','tel',false,u.phone)+
 `<label class="full">Semester (optional)<select name="semester"><option value="">Not specified</option>${options(Array.from({length:12},(_,i)=>String(i+1)),u.semester)}</select></label>
 <div class="full"><label>Profile picture (optional)<input type="file" accept="image/png,image/jpeg,image/webp" onchange="pick(this)"></label><small>JPG, PNG or WebP up to 5 MB. Only your name appears in chats.</small><div id="preview"></div></div>`,
 'Save changes',v=>act('profile',{...v,avatar:uploads[0]||''},()=>tell('Profile saved')),btn('Sign out',"act('logout')",'danger'))
 uploads=u.avatar?[u.avatar]:[];preview()
}
function picker(multi=false){
 return `<div class="full"><label>${multi?'Item photos (up to 5)':'Private proof photo (optional)'}<input type="file" accept="image/png,image/jpeg,image/webp" ${multi?'multiple':''} onchange="pick(this)"></label>
 <small>Up to 5 MB each. ${multi?'Found items require a photo. Cover ID numbers, barcodes and private details.':''}</small><div class="photos" id="preview"></div></div>`
}
function preview(){
 if($('portrait')){
  const src=uploads[0]
  $('portrait').innerHTML=src?`<img class="portrait" src="${src.startsWith('data:')?src:imageURL(src)}" alt="Your profile picture">`:`<span class="initial">${esc(state.user.name[0])}</span>`
  $('preview').innerHTML=src?btn('Remove picture',"uploads=[];preview()",'plain'):''
  return
 }
 $('preview').innerHTML=uploads.map((s,i)=>`<div><img class="photo" alt="Preview" src="${s.startsWith('data:')?s:'/media/'+s}">${btn('Remove',`uploads.splice(${i},1);preview()`)}</div>`).join('')
}
async function pick(el){
 const submit=el.form.querySelector('button.primary')
 submit.disabled=true
 try{
  if(!el.files.length)return
  if(uploads.length+el.files.length>5)throw Error('Maximum five images.')
  for(const file of el.files){
   if(file.size>5242880 || !['image/jpeg','image/png','image/webp'].includes(file.type))throw Error('Use JPG, PNG or WebP up to 5 MB.')
   const url=await new Promise((resolve,reject)=>{const r=new FileReader();r.onload=()=>resolve(r.result);r.onerror=reject;r.readAsDataURL(file)})
   const img=new Image();img.src=url;await img.decode()
   if(!el.isConnected)return
   if(!el.multiple)uploads=[];uploads.push(url);preview()
  }
 }catch(e){tell(e.message)}finally{el.value='';submit.disabled=false}
}
function report(id){
 const r=get(id)||{}
 form(id?'Edit report':'Report an item',`<label>Report type<select name="type">${options(['Lost','Found'],r.type)}</select></label>`+
 input('name','Item name','text',true,r.name)+choice('category','Category',categories,r.category)+choice('location','Campus location',state.locations,r.location)+
 input('exact','Exact location (optional)','text',false,r.exact)+input('colour','Colour (optional)','text',false,r.colour)+input('brand','Brand (optional)','text',false,r.brand)+input('date','Incident date','date',true,r.date)+input('time','Time (optional)','time',false,r.time)+
 `<label class="full">Public description<textarea required name="description" maxlength="2000" placeholder="Leave out private details used to prove ownership.">${esc(r.description)}</textarea></label>`+picker(true),
 id?'Save changes':'Publish report',v=>{
  if(id && v.type!==r.type && state.claims.some(c=>c.report===id && ['Pending','Chat'].includes(c.status))){
   if(!confirm('Changing the type closes pending requests and makes existing chats read-only. Continue?'))return
   v.closeChats=true
  }
  if(v.type==='Found'&&!uploads.length)return tell('Please upload a photo of the found item.')
  act('publish',{...v,id,images:uploads},()=>{
   go(id?'My Reports':'Browse')
   if(!id)document.getElementById('list').scrollIntoView({block:'start'})
   tell(id?'Changes saved':'Published in Browse · All items')
  })
 })
 uploads=[...(r.images||[])];preview()
}
const photo=s=>s?`<a href="${imageURL(s)}" target="_blank" rel="noopener"><img class="photo" alt="View full image" src="${imageURL(s)}"></a>`:''
function isFinder(c){
 return get(c.report).type==='Lost'?c.user===me:c.user!==me
}
function activeChat(id){
 return state.claims.find(c=>c.report===id && c.user===me && ['Chat','Pending','Approved'].includes(c.status))
}
function contactButtons(r){
 if(r.owner===me)return ''
 const c=activeChat(r.id)
 if(c)return btn('Open chat',`chat(${c.id})`,'primary')
 if(r.status!=='Open')return ''
 return btn(r.type==='Lost'?'I found this':'Message finder',`contact(${r.id})`,'primary')+
  (r.type==='Found'?btn('Claim item',`startClaim(${r.id})`):'')
}
function contact(id){
 if(!me)return auth(false,()=>get(id)?.owner===me?detail(id):contact(id))
 const r=get(id)
 const c=activeChat(id)
 if(c)return chat(c.id)
 if(!r||r.status!=='Open')return tell('This report is no longer open.')
 form(r.type==='Lost'?'Message the owner':'Message the finder',
 `<p class="full"><strong>${esc(r.name)}</strong> · ${esc(r.location)}</p><label class="full">Private message<textarea rows="4" required maxlength="2000" name="text" placeholder="${r.type==='Lost'?'Tell the owner where you found it.':'Describe your item or ask a question.'}"></textarea></label>`,
 'Send message',v=>act('contact',{id,...v},()=>{go('Chats');const thread=activeChat(id);if(thread)chat(thread.id)}))
}
function detail(id){
 const r=get(id)
 if(!r)return tell('Report no longer available.')
 const mine=r.owner===me
 const incoming=state.claims.filter(c=>c.report===id)
 let html=`<div class="row">${tag(r)}${esc(r.category)}</div><div class="photos">${r.images.map(photo).join('')}</div>
 <p>${esc([r.location,r.exact,r.date,r.time].filter(Boolean).join(' · '))}</p>
 <p>${esc([r.brand,r.colour].filter(Boolean).join(' · '))}</p><p>${esc(r.description)}</p><div class="actions">`
 if(mine){
  if(r.status==='Open'){
   html+=btn('Edit',`report(${id})`)
   if(r.type==='Lost')html+=btn('Mark recovered',`act('recover',{id:${id}})`)
  }
  html+=btn('Delete',`removeItem(${id})`,'danger')
 }else{
  html+=contactButtons(r)
 }
 html+='</div>'
 if(incoming.length)html+='<h3>Claims &amp; chat</h3>'+incoming.map(claimLink).join('')
 if(mine && r.matches.length)html+='<h3>Suggested matches</h3>'+r.matches.map(m=>btn(esc(get(m.id).name)+' · '+m.score+'%',`detail(${m.id})`)).join(' ')
 box(r.name,html)
}
function removeItem(id){
 if(confirm('Delete this report? Its claims and private conversations will close and be removed. This cannot be undone.'))act('delete',{id})
}
function startClaim(id,cid=0){
 if(!me)return auth(false,()=>get(id)?.owner===me?detail(id):startClaim(id))
 const r=get(id)
 if(!r || r.status!=='Open')return tell('This report is no longer open.')
 const existing=state.claims.find(c=>c.report===id&&c.user===me&&['Pending','Approved'].includes(c.status))
 if(existing)return chat(existing.id)
 form('Claim '+get(id).name,`<p class="full">Only you and the finder can see this evidence.</p><label class="full">Ownership details<textarea required maxlength="2000" name="details"></textarea></label>`+
 input('mark','Unique mark (optional)','text',false)+(r.type==='Lost'?'':`<label>Link my lost report<select name="lost"><option value="0">None</option>${state.items.filter(r=>r.owner===me&&r.type==='Lost'&&r.status==='Open').map(r=>`<option value="${r.id}">#${r.id} ${esc(r.name)}</option>`).join('')}</select></label>`)+picker(),'Submit claim',v=>act(cid?'evidence':'claim',{...v,id:cid||id,lost:Number(v.lost||0),proof:uploads[0]},()=>go('My Claims')))
}
function claimLink(c){
 return `<article class="row"><div class="spacer"><strong>${esc(get(c.report).name)} · ${esc(c.peer)}</strong><small>#${c.id} · ${stamp(c.at)} · ${c.status}</small></div>${btn('Review &amp; chat',`chat(${c.id})`)}</article>`
}
function decisions(c){
 const finder=isFinder(c)
 const action=(label,op)=>btn(label,`decision('${op}',${c.id})`)
 let h=`<span class="tag">${c.status}</span>`
 if(c.status==='Chat'&&!finder&&get(c.report).status==='Open')h+=btn('Submit ownership proof',`startClaim(${c.report},${c.id})`,'primary')
 if(c.status==='Pending'){
  if(!finder)h+=action('Withdraw','withdraw')
  else if(c.first && get(c.report).status==='Open')h+=action('Approve','approve')+action('Reject','reject')
  else h+='<small>Waiting for an earlier claim.</small>'
 }
 if(c.status==='Approved')h+=(finder?c.handed:c.received)?'<small>Waiting for the other student.</small>':action(finder?'I have handed over the item':'I have received the item','confirm')
 if(state.undo===c.id)h+=action('Undo return','undo')
 return h
}
function decision(op,id){
 if(confirm('Confirm this action?'))act(op,{id},()=>chat(id))
}
function thread(c){
 $('thread').innerHTML=c.messages.map(m=>`<div class="bubble ${m.sender===me?'mine':''}"><small>${m.sender===me?'You':esc(c.peer)} · ${stamp(m.at)}</small>${esc(m.text)}${photo(m.image)}</div>`).join('')||'<small>No messages yet.</small>'
 $('thread').scrollTop=$('thread').scrollHeight
}
async function markSeen(id){
 try{
  const res=await fetch('/api',{method:'POST',headers:{'Content-Type':'application/json','X-Evora':'1'},body:JSON.stringify({op:'seen',id})})
  if(res.ok && state.user){
   for(const n of state.notes)if(n.claim===id)n.read=true
   nav();if(screen==='Chats')inbox()
  }
 }catch{}
}
function chat(id){
 const c=claim(id)
 if(!c)return tell('Claim unavailable.')
 const open=['Chat','Pending','Approved'].includes(c.status)
 if(state.notes.some(n=>n.claim===id&&!n.read))markSeen(id)
 box(get(c.report).name+' · '+c.peer,`${c.details?'<small>Private ownership details</small>':'<small>Private conversation · confirm ownership before handover.</small>'}<p>${esc(c.details)} ${esc(c.mark)}</p>${photo(c.proof)}
 <div class="row" id="decisions">${decisions(c)}</div><div class="thread" id="thread"></div>`+
 (open?`<form id="send">${input('text','Message','text',false)} <details><summary>Attach a photo</summary>${picker()}</details><button class="primary">Send</button></form>`:'<small>This conversation is read-only.</small>'))
 currentChat=id;thread(c)
 if(open)$('send').onsubmit=e=>{e.preventDefault();act('message',{id,...values(e.target),proof:uploads[0]},()=>chat(id))}
}
refresh().catch(e=>tell(e.message))
setInterval(()=>{if(!busy && !document.hidden)refresh(true).catch(()=>tell('Connection lost. Retrying…'))},3000)
