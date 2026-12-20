R"WAVE_M(

function value=penta_wave_plot_label(value,values)
for n=1:numel(values)
    number=values{n};
    token=strfind(value,'{}');
    if isempty(token)||~isscalar(number)||~isreal(number)||~isfinite(number)
        error('Portable formatted labels require one placeholder per finite real scalar value');
    end
    index=token(1);
    value=[value(1:index-1),sprintf('%.15g',number),value(index+2:end)]; %#ok<AGROW>
end
value=penta_plot_text(value);
end

function artists=penta_wave_artists(ax)
children=flipud(ax.Children);
selected=false(size(children));
for n=1:numel(children)
    child=children(n);
    selected(n)=(strcmp(child.Type,'line')&&~isappdata(child,'penta_marker_proxy'))||...
        isequal(getappdata(child,'penta_mesh_marker'),true);
end
artists=children(selected);
end

function artist=penta_wave_legend_artist(ax,artist)
if ~isequal(getappdata(artist,'penta_mesh_marker'),true),return;end
proxy=getappdata(artist,'penta_marker_proxy');
if isempty(proxy)||~isgraphics(proxy)
    % The patch draws all triangles. Use one diamond to key their marker series.
    proxy=line(ax,NaN,NaN,'LineStyle','none','Marker','d','MarkerSize',7,...
        'Color',artist.FaceColor,'MarkerFaceColor',artist.FaceColor);
    setappdata(proxy,'penta_marker_proxy',true);
    setappdata(artist,'penta_marker_proxy',proxy);
end
artist=proxy;
end

function penta_wave_clear_plot(ax,keepColorbar)
delete(ax.Children);
if isappdata(ax,'penta_field_artist'), rmappdata(ax,'penta_field_artist'); end
if ~keepColorbar && ~isempty(ax.Colorbar) && isgraphics(ax.Colorbar), delete(ax.Colorbar);end
end

function penta_wave_apply_field_style(ax,style)
if isfield(style,'color_map')
    colors=style.color_map;
    if size(colors,2)~=3 || size(colors,1)<2 || size(colors,1)>8192 || any(~isfinite(colors(:))|colors(:)<0|colors(:)>1)
        error('Color map requires 2..8192 RGB rows in [0, 1]');
    end
    ramp=interp1(linspace(0,1,size(colors,1)),colors,linspace(0,1,256));
    colormap(ax,ramp);
end
if isfield(style,'color_limits')
    limits=reshape(style.color_limits,1,[]);
    if numel(limits)~=2||any(~isfinite(limits))||limits(1)>=limits(2)
        error('Color limits require two finite increasing values');
    end
    caxis(ax,limits);
end
end

function penta_wave_grid_plot(ax,name,x,y,values)
options=getappdata(ax,'penta_plot_style');
if isempty(options), options=struct; end
held=penta_plot_get(options,'hold',false);
previous=getappdata(ax,'penta_plot_dimension');
dimension=2+strcmp(name,'surf');
if held && ~isempty(previous) && previous~=dimension && ~isempty(ax.Children)
    error('Held plots must have the same dimensions');
end
if ~held, penta_wave_clear_plot(ax,true); end
if dimension==3
    [X,Y]=meshgrid(x,y);
    field=surface(ax,X,Y,values,'EdgeColor','none');
    if ~isequal(previous,3), view(ax,3); end
else
    % Locate a cell's edges halfway between its plotted centre and neighbour.
    xx=[x(1)-(x(2)-x(1))/2;(x(1:end-1)+x(2:end))/2;x(end)+(x(end)-x(end-1))/2];
    yy=[y(1)-(y(2)-y(1))/2;(y(1:end-1)+y(2:end))/2;y(end)+(y(end)-y(end-1))/2];
    [X,Y]=meshgrid(xx,yy);
    padded=[values,values(:,end);values(end,:),values(end,end)];
    field=surface(ax,X,Y,zeros(size(X)),padded,'EdgeColor','none','FaceColor','flat');
    if ~isequal(previous,2), view(ax,2); end
end
setappdata(ax,'penta_plot_dimension',dimension);
setappdata(ax,'penta_field_artist',field);
if ~isfield(options,'color_map'), colormap(ax,parula(256)); end
if isempty(ax.Colorbar)||~isgraphics(ax.Colorbar), colorbar(ax); end
penta_apply_plot_style(ax,struct);
end

function penta_wave_marker_mesh(ax,mesh)
if ~isstruct(mesh)||~strcmp(mesh.format,'PentarnionSurfaceMesh-v1')||...
        ~strcmp(mesh.coordinate_kind,'real')||mesh.embedding_dimension~=2
    error('Portable meshplot currently expects a two-dimensional real surface mesh');
end
pts=mesh.vertices;tri=mesh.triangles;
if size(pts,2)~=2||size(tri,2)~=3||size(pts,1)>1000000||size(tri,1)>1000000||...
        any(~isfinite(pts(:)))||any(~isfinite(tri(:))|tri(:)~=fix(tri(:))|tri(:)<1|tri(:)>size(pts,1))
    error('Invalid portable triangle mesh');
end
options=getappdata(ax,'penta_plot_style');if isempty(options),options=struct;end
held=penta_plot_get(options,'hold',false);
previous=getappdata(ax,'penta_plot_dimension');
if held&&~isempty(previous)&&previous~=2&&~isempty(ax.Children)
    error('Held plots must have the same dimensions');
end
if ~held, penta_wave_clear_plot(ax,false);end
vertices=[pts,zeros(size(pts,1),1)];
marker=patch(ax,'Faces',tri,'Vertices',vertices,'FaceColor',[.71,.31,.16],'EdgeColor','none');
setappdata(marker,'penta_mesh_marker',true);
setappdata(ax,'penta_plot_dimension',2);
if ~isequal(previous,2),view(ax,2);end
penta_apply_plot_style(ax,struct);
end

function penta_wave_load_template(ax,path)
entry=dir(path);
if isempty(entry)||entry.bytes>1024*1024, error('Missing or oversized checked plot template');end
metadata=jsondecode(fileread(path));
if ~strcmp(metadata.format,'PentarnionPlotTemplate')||metadata.version~=1
    error('Unsupported plot template format');
end
style=metadata.style;bounds=[];legendLabels=[];
if isfield(style,'limits'),bounds=style.limits;style=rmfield(style,'limits');end
if isfield(style,'legend_labels'),legendLabels=style.legend_labels;style=rmfield(style,'legend_labels');end
penta_apply_plot_style(ax,penta_plot_options(style,{'font_family','font_size','line_width',...
    'line_style','colors','legend_visible','context_visible','title_near_axes','equal','hold',...
    'grid_visible','legend_location','legend_box','color_limits','color_map'},'loadplottemplate'));
if isfield(metadata,'labels')&&iscell(metadata.labels)&&numel(metadata.labels)==5
    names={'title','xlabel','ylabel','zlabel','caption'};
    for k=1:numel(names),penta_set_plot_label(ax,names{k},penta_plot_text(metadata.labels{k}));end
end
if iscell(bounds)
    names={'xlim','ylim','zlim'};
    for n=1:min(3,numel(bounds)),if ~isempty(bounds{n}),penta_plot_bounds(ax,names{n},bounds{n});end;end
end
if ~isempty(legendLabels),penta_checked_legend(ax,legendLabels);end
penta_apply_plot_style(ax,struct);
end

function penta_wave_write_csv(values,path,settings)
options=penta_plot_options(settings,{'header'},'writematrix');
[directory,~,extension]=fileparts(path);
if ~strcmpi(extension,'.csv'),error('Portable writematrix requires a CSV destination');end
if ~isnumeric(values)||~ismatrix(values)||~isreal(values)||numel(values)>10000000||any(~isfinite(values(:)))
    error('Portable CSV output requires a finite real matrix');
end
header=penta_plot_get(options,'header','');
if ~isempty(header)&&(sum(header==',')+1~=size(values,2)||any(ismember(header,[char(0),char(10),char(13),'"'])))
    error('CSV header must contain one unquoted name per column');
end
temporary=[tempname(directory),'.csv'];
cleanup=onCleanup(@()penta_delete_plot_temp(temporary));
[file,message]=fopen(temporary,'w','n','UTF-8');
if file<0,error('%s',message);end
try
    if ~isempty(header),fprintf(file,'%s\n',header);end
    if size(values,2)>0
        pattern=[repmat('%.17g,',1,size(values,2)-1),'%.17g\n'];
        fprintf(file,pattern,values.');
    end
catch fault
    fclose(file);
    rethrow(fault);
end
fclose(file);
[ok,message]=movefile(temporary,path,'f');
if ~ok,error('%s',message);end
end

function result=penta_wave_movie_capabilities()
profiles=VideoWriter.getProfiles();
available={profiles.Name};
result=struct('mp4',any(strcmp(available,'MPEG-4')),'avi',any(strcmp(available,'Motion JPEG AVI')));
end

function number=penta_wave_movie_integer(value,description,minimum,maximum)
if ~isscalar(value)||~isfinite(value)||value~=fix(value)||value<minimum||value>maximum
    error('%s must be an integer between %d and %d',description,minimum,maximum);
end
number=value;
end

function rate=penta_wave_movie_fps(rate)
if ~isscalar(rate)||~isfinite(rate)||rate<=0||rate>120
    error('Movie fps must be positive and at most 120');
end
end

function penta_wave_remove_frames(directory)
files=dir(fullfile(directory,'frame-*.png'));
for n=1:numel(files),if ~files(n).isdir,delete(fullfile(directory,files(n).name));end;end
if isfolder(directory),rmdir(directory);end
end

function result=penta_wave_movie(name,root,varargin)
persistent recordings next
if isempty(recordings),recordings=containers.Map('KeyType','double','ValueType','any');next=0;end
result=[];
if strcmp(name,'moviecreate')
    number=varargin{1};
    figures=findall(groot,'Type','figure','Number',number);
    if isempty(figures),error('moviecreate requires an existing figure');end
    options=struct;if numel(varargin)==2,options=varargin{2};end
    options=penta_plot_options(options,{'fps','max_frames','max_bytes'},name);
    directory=tempname;
    [ok,message]=mkdir(directory);
    if ~ok,error('%s',message);end
    guard=onCleanup(@()penta_wave_remove_frames(directory));
    record=struct('figure',figures(1),'directory',directory,'guard',guard,'frames',0,'bytes',0,...
        'fps',penta_wave_movie_fps(penta_plot_get(options,'fps',10)),...
        'limit',penta_wave_movie_integer(penta_plot_get(options,'max_frames',240),'max_frames',1,240),...
        'maxBytes',penta_wave_movie_integer(penta_plot_get(options,'max_bytes',256*1024^2),'max_bytes',1024,1024^3-1));
    next=next+1;
    recordings(next)=record;
    result=struct('figure',number,'penta_movie_identifier',next);
    return
end
handle=varargin{1};
if ~isstruct(handle)||~isfield(handle,'penta_movie_identifier')||~isKey(recordings,handle.penta_movie_identifier)
    error('Invalid or closed portable movie recording');
end
identifier=handle.penta_movie_identifier;
record=recordings(identifier);
switch name
case 'moviecapture'
    if record.frames>=record.limit||~isgraphics(record.figure),error('Movie is closed or exceeds max_frames');end
    figureHandle=record.figure;
    if record.frames==0
        panels=findall(figureHandle,'Type','axes');
        if numel(panels)>1,dimensions=[12,5.6];else,dimensions=[9.6,8];end
        figureHandle.Units='inches';placement=figureHandle.Position;
        figureHandle.Position=[placement(1:2),dimensions];
        figureHandle.PaperUnits='inches';figureHandle.PaperPositionMode='manual';
        figureHandle.PaperPosition=[0,0,dimensions];figureHandle.PaperSize=dimensions;
    end
    drawnow;
    for ax=reshape(findall(figureHandle,'Type','axes'),1,[])
        if ~isempty(ax.Legend)&&isgraphics(ax.Legend),penta_position_legend(ax,ax.Legend);end
    end
    frame=fullfile(record.directory,sprintf('frame-%05d.png',record.frames+1));
    print(figureHandle,frame,'-dpng','-r100');
    data=dir(frame);
    if record.bytes+data.bytes>record.maxBytes
        delete(frame);error('Movie captures exceed max_bytes');
    end
    record.frames=record.frames+1;record.bytes=record.bytes+data.bytes;
    recordings(identifier)=record;
    result=record.frames;
case 'movieinfo'
    result=struct('frames',record.frames,'position',record.frames,'retained_bytes',record.bytes,...
        'fps',record.fps,'duration_seconds',record.frames/record.fps,...
        'display_time',max(0,record.frames-1)/record.fps,'state','paused');
case 'movieclose'
    remove(recordings,identifier);
case 'movieexport'
    path=penta_bundle_plot_path(root,varargin{2});
    options=struct;if numel(varargin)==3,options=varargin{3};end
    result=penta_wave_movie_export(record,path,options);
otherwise
    error('Unknown portable movie command %s',name);
end
end

function result=penta_wave_movie_export(record,path,settings)
options=penta_plot_options(settings,{'format','width','height','fps','overwrite',...
    'max_bytes','max_seconds','create_directory'},'movieexport');
if record.frames<1,error('movieexport requires a captured recording');end
kind=penta_plot_get(options,'format','avi');
[destination,~,extension]=fileparts(path);
if ~ismember(kind,{'mp4','avi'})||~strcmpi(extension,['.',kind])
    error('Movie destination extension must agree with the selected mp4 or avi format');
end
width=penta_wave_movie_integer(penta_plot_get(options,'width',640),'width',160,4096);
height=penta_wave_movie_integer(penta_plot_get(options,'height',360),'height',120,4096);
if mod(width,2)||mod(height,2),error('Portable movie dimensions must be even');end
rate=penta_wave_movie_fps(penta_plot_get(options,'fps',record.fps));
seconds=penta_plot_get(options,'max_seconds',60);
if ~isscalar(seconds)||~isfinite(seconds)||seconds<=0||seconds>600
    error('max_seconds must be positive and at most 600');
end
maximum=penta_wave_movie_integer(penta_plot_get(options,'max_bytes',256*1024^2),'max_bytes',1024,1024^3-1);
if penta_plot_get(options,'create_directory',false)&&~isfolder(destination)
    [ok,message]=mkdir(destination);if ~ok,error('%s',message);end
end
overwrite=penta_plot_get(options,'overwrite',false);
if isfile(path)&&~overwrite,error('Movie destination exists; set overwrite=1 explicitly');end
if strcmp(kind,'mp4'),profile='MPEG-4';codec='H.264';else,profile='Motion JPEG AVI';codec='MJPEG';end
temporary=[tempname(destination),'.',kind];
cleanup=onCleanup(@()penta_delete_plot_temp(temporary));
writer=VideoWriter(temporary,profile);
writer.FrameRate=rate;writer.Quality=90;
clock=tic;open(writer);
try
    for n=1:record.frames
        if toc(clock)>seconds,error('Portable movie export exceeded max_seconds');end
        frame=imread(fullfile(record.directory,sprintf('frame-%05d.png',n)));
        writeVideo(writer,penta_wave_resize_frame(frame,width,height));
    end
catch fault
    close(writer);
    rethrow(fault);
end
close(writer);
entry=dir(temporary);
if isempty(entry)||entry.bytes<=0||entry.bytes>maximum,error('Encoded movie is empty or exceeds max_bytes');end
if overwrite,[ok,message]=movefile(temporary,path,'f');
elseif isfile(path),error('Movie destination exists; set overwrite=1 explicitly');
else,[ok,message]=movefile(temporary,path);end
if ~ok,error('%s',message);end
result=struct('frames',record.frames,'bytes',entry.bytes,'width',width,'height',height,...
    'fps',rate,'duration_seconds',record.frames/rate,'path',path,'manifest','',...
    'codec',codec,'format',kind,'status','exported');
end

function resized=penta_wave_resize_frame(frame,width,height)
if ndims(frame)==2,frame=repmat(frame,1,1,3);end
[sourceHeight,sourceWidth,~]=size(frame);
scale=min(width/sourceWidth,height/sourceHeight);
scaledWidth=max(1,round(scale*sourceWidth));
scaledHeight=max(1,round(scale*sourceHeight));
[X,Y]=meshgrid(linspace(1,sourceWidth,scaledWidth),linspace(1,sourceHeight,scaledHeight));
left=floor((width-scaledWidth)/2);
top=floor((height-scaledHeight)/2);
resized=255*ones(height,width,3,'uint8');
for channel=1:3
    resized(top+(1:scaledHeight),left+(1:scaledWidth),channel)=...
        uint8(interp2(double(frame(:,:,channel)),X,Y,'linear'));
end
end
)WAVE_M"

